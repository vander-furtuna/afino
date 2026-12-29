// audio effect loaded by the windows audio service
#include "../core/filters.h"
#include "../windows/apo.h"
#include "../windows/shared_memory.h"
#include "version.h"
#include <mmdeviceapi.h>
#include <propsys.h>
#include <propidl.h>
#include <atomic>
#include <cstddef>
#include <new>

namespace {

std::atomic<long> g_objects{0};

bool sameGuid(REFGUID a, REFGUID b) { return memcmp(&a, &b, sizeof(GUID)) == 0; }

// windows starts every version of this structure the same way
struct InitStart {
    UINT32 size;
    CLSID clsid;
    IPropertyStore* endpoint;
};
static_assert(offsetof(InitStart, endpoint) == 24);
const PROPERTYKEY kEndpointGuid = {{0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}}, 4};

// which output this copy of the engine is playing on
std::wstring outputName(UINT32 size, const BYTE* data) {
    std::wstring name;
    if (data && size >= sizeof(InitStart)) {
        const auto* start = reinterpret_cast<const InitStart*>(data);
        PROPVARIANT v;
        PropVariantInit(&v);
        if (start->size == size && sameGuid(start->clsid, CLSID_Engine) && start->endpoint && SUCCEEDED(start->endpoint->GetValue(kEndpointGuid, &v)) && v.vt == VT_LPWSTR && v.pwszVal) name = v.pwszVal;
        PropVariantClear(&v);
    }
    if (name.empty() || name.size() > 64 || name.find(L'\\') != std::wstring::npos) return L"GERAL";
    CharUpperBuffW(name.data(), static_cast<DWORD>(name.size()));
    return name;
}

// the engine only takes 32-bit float, from 1 to 8 channels
bool readFormat(IAudioMediaType* type, UINT32& channels, double& rate) {
    if (!type) return false;
    const WAVEFORMATEX* f = type->GetAudioFormat();
    if (!f || f->wBitsPerSample != 32) return false;
    if (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        if (f->cbSize < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) return false;
        if (!sameGuid(reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(f)->SubFormat, kSubtypeFloat)) return false;
    } else if (f->wFormatTag != WAVE_FORMAT_IEEE_FLOAT) {
        return false;
    }
    if (f->nChannels < 1 || f->nChannels > static_cast<WORD>(afino::kMaxChannels)) return false;
    if (f->nSamplesPerSec < 8000 || f->nSamplesPerSec > 384000) return false;
    channels = f->nChannels;
    rate = f->nSamplesPerSec;
    return true;
}

class Effect final : public IAudioProcessingObject,
                     public IAudioProcessingObjectConfiguration,
                     public IAudioProcessingObjectRT,
                     public IAudioSystemEffects {
public:
    explicit Effect(IUnknown* outer) : inner_(this), outer_(outer ? outer : &inner_) { ++g_objects; }
    ~Effect() { --g_objects; }

    IUnknown* inner() { return &inner_; }

    // the audio service may wrap the effect in an object of its own
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override { return outer_->QueryInterface(iid, out); }
    ULONG STDMETHODCALLTYPE AddRef() override { return outer_->AddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return outer_->Release(); }

    HRESULT STDMETHODCALLTYPE Reset() override {
        if (locked_) return S_OK;
        engine_.reset();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetLatency(LONGLONG* time) override {
        if (!time) return E_POINTER;
        *time = 0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(ApoRegProperties** out) override {
        if (!out) return E_POINTER;
        *out = static_cast<ApoRegProperties*>(CoTaskMemAlloc(sizeof(ApoRegProperties)));
        if (!*out) return E_OUTOFMEMORY;
        ZeroMemory(*out, sizeof(ApoRegProperties));
        ApoRegProperties& p = **out;
        p.clsid = CLSID_Engine;
        p.flags = 15;  // in place, and same rate, channels and bits on both sides
        lstrcpynW(p.friendlyName, kEffectName, 256);
        p.majorVersion = AFINO_VERSION_MAJOR;
        p.minorVersion = AFINO_VERSION_MINOR;
        p.minInput = p.maxInput = p.minOutput = p.maxOutput = 1;
        p.maxInstances = 0xffffffff;
        p.numInterfaces = 1;
        p.interfaces[0] = kIidApo;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Initialize(UINT32 size, BYTE* data) override {
        if (initialized_) return kApoAlreadyInitialized;
        if ((size && !data) || (!size && data)) return E_INVALIDARG;
        initialized_ = true;
        output_ = outputName(size, data);
        if (link_.open(output_)) {
            link_->version = 5;
            ++link_->created;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(IAudioMediaType* opposite, IAudioMediaType* wanted, IAudioMediaType** supported) override {
        return checkFormat(opposite, wanted, supported);
    }
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(IAudioMediaType* opposite, IAudioMediaType* wanted, IAudioMediaType** supported) override {
        return checkFormat(opposite, wanted, supported);
    }

    HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32* count) override {
        if (!count) return E_POINTER;
        if (!channels_) return kApoNotInitialized;
        *count = channels_;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 inputs, ApoConnectionDescriptor** in, UINT32 outputs, ApoConnectionDescriptor** out) override {
        if (!initialized_) return kApoNotInitialized;
        if (locked_) return kApoLocked;
        if (inputs != 1 || outputs != 1) return kApoConnectionCount;
        if (!in || !out || !in[0] || !out[0]) return E_POINTER;
        UINT32 inChannels = 0, outChannels = 0;
        double inRate = 0, outRate = 0;
        if (!readFormat(in[0]->format, inChannels, inRate) || !readFormat(out[0]->format, outChannels, outRate)) {
            noteRefusal(in[0]->format);
            return kApoFormatNotSupported;
        }
        if (inChannels != outChannels || inRate != outRate) return kApoFormatNotSupported;
        channels_ = inChannels;
        maxFrames_ = out[0]->maxFrameCount;
        // the newest settings come from the tool; after a restart, from the registry
        afino::Settings s;
        link_.open(output_);
        seen_ = 0;
        if (!link_.get() || !link_->settings.read(s, seen_)) loadSettings(output_, s);
        wanted_ = s;
        alone_ = ownerGone();
        engine_.prepare(inRate, inChannels, effective());
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        ticksPerSecond_ = f.QuadPart;
        if (Shared* p = link_.get()) {
            p->rate = static_cast<UINT32>(inRate);
            p->channels = inChannels;
            ++p->prepared;
        }
        locked_ = true;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE UnlockForProcess() override {
        if (!locked_) return kApoAlreadyUnlocked;
        locked_ = false;
        return S_OK;
    }

    void STDMETHODCALLTYPE APOProcess(UINT32 inputs, ApoConnectionProperty** in, UINT32 outputs, ApoConnectionProperty** out) override {
        if (!locked_ || inputs != 1 || outputs != 1) return;
        const UINT32 frames = in[0]->validFrameCount;
        float* output = reinterpret_cast<float*>(out[0]->buffer);
        out[0]->validFrameCount = frames;
        if (in[0]->flags == kBufferInvalid || frames > maxFrames_) {
            out[0]->validFrameCount = 0;
            out[0]->flags = in[0]->flags;
            return;
        }
        const bool quiet = in[0]->flags == kBufferSilent;
        Shared* shared = link_.get();
        if (shared) {
            afino::Settings s;
            const bool news = shared->settings.read(s, seen_), alone = ownerGone();
            if (news) wanted_ = s;
            if (news || alone != alone_) {
                alone_ = alone;
                engine_.change(effective());
            }
        }
        const float* input = quiet ? nullptr : reinterpret_cast<const float*>(in[0]->buffer);
        const double before = shared ? energy(input, frames) : 0;
        LARGE_INTEGER start, end;
        QueryPerformanceCounter(&start);
        engine_.process(input, output, frames);
        QueryPerformanceCounter(&end);
        if (Shared* p = shared) {
            const uint64_t ticks = end.QuadPart - start.QuadPart;
            p->busyTicks.fetch_add(ticks, std::memory_order_relaxed);
            const auto micros = static_cast<uint32_t>(ticks * 1000000 / ticksPerSecond_);
            if (micros > p->slowestMicros.load(std::memory_order_relaxed)) p->slowestMicros.store(micros, std::memory_order_relaxed);
            p->lowestGainMilli.store(static_cast<uint32_t>(engine_.lowestGain() * 1000), std::memory_order_relaxed);
            p->frames.fetch_add(frames, std::memory_order_relaxed);
            p->inputEnergy.store(p->inputEnergy.load(std::memory_order_relaxed) + before, std::memory_order_relaxed);
            notePeaks(*p, output, frames);
            p->outputEnergy.store(p->outputEnergy.load(std::memory_order_relaxed) + energy(output, frames), std::memory_order_relaxed);
        }
        out[0]->flags = quiet && engine_.silent() ? kBufferSilent : kBufferValid;
    }

    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 frames) override { return frames; }
    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 frames) override { return frames; }

private:
    struct Inner final : IUnknown {
        explicit Inner(Effect* e) : effect(e) {}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
            if (!out) return E_POINTER;
            *out = nullptr;
            if (sameGuid(iid, kIidUnknown)) *out = static_cast<IUnknown*>(this);
            else if (sameGuid(iid, kIidApo)) *out = static_cast<IAudioProcessingObject*>(effect);
            else if (sameGuid(iid, kIidApoConfig)) *out = static_cast<IAudioProcessingObjectConfiguration*>(effect);
            else if (sameGuid(iid, kIidApoRt)) *out = static_cast<IAudioProcessingObjectRT*>(effect);
            else if (sameGuid(iid, kIidEffects)) *out = static_cast<IAudioSystemEffects*>(effect);
            else return E_NOINTERFACE;
            static_cast<IUnknown*>(*out)->AddRef();
            return S_OK;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
        ULONG STDMETHODCALLTYPE Release() override {
            const long left = --refs;
            if (!left) delete effect;
            return left;
        }
        Effect* effect;
        std::atomic<long> refs{1};
    };

    // when the app closes or crashes, the original sound comes back
    bool ownerGone() const {
        const Shared* p = link_.get();
        return p && p->settings.used() && awakeTime() > p->heartbeat.load(std::memory_order_relaxed) + kAliveFor;
    }
    afino::Settings effective() const {
        afino::Settings s = wanted_;
        if (s.owned && alone_) s.on = 0;
        return s;
    }

    double energy(const float* samples, UINT32 frames) const {
        double sum = 0;
        if (samples)
            for (UINT32 i = 0; i < frames * channels_; ++i) sum += static_cast<double>(samples[i]) * samples[i];
        return std::isfinite(sum) ? sum / channels_ : 0;
    }

    // windows lists the channels in pairs, left and then right
    void notePeaks(Shared& p, const float* samples, UINT32 frames) const {
        float side[2] = {};
        for (UINT32 i = 0; i < frames; ++i)
            for (UINT32 ch = 0; ch < channels_; ++ch) {
                const float x = std::fabs(samples[i * channels_ + ch]);
                if (x > side[ch % 2]) side[ch % 2] = x;
            }
        raisePeak(p.peakLeft, side[0]);
        raisePeak(p.peakRight, side[channels_ > 1]);
        raisePeak(p.held, static_cast<float>(1 - engine_.recentGain()));
    }

    void noteRefusal(IAudioMediaType* type) {
        Shared* p = link_.get();
        const WAVEFORMATEX* f = type ? type->GetAudioFormat() : nullptr;
        if (!p) return;
        ++p->refused;
        p->refusedTag = f ? f->wFormatTag : 0;
        p->refusedBits = f ? f->wBitsPerSample : 0;
    }

    static HRESULT checkFormat(IAudioMediaType* opposite, IAudioMediaType* wanted, IAudioMediaType** supported) {
        if (!wanted || !supported) return E_POINTER;
        *supported = nullptr;
        UINT32 channels = 0, otherChannels = 0;
        double rate = 0, otherRate = 0;
        if (!readFormat(wanted, channels, rate)) return kApoFormatNotSupported;
        if (opposite) {
            if (!readFormat(opposite, otherChannels, otherRate)) return kApoFormatNotSupported;
            if (channels != otherChannels || rate != otherRate) {
                *supported = opposite;
                opposite->AddRef();
                return S_FALSE;
            }
        }
        *supported = wanted;
        wanted->AddRef();
        return S_OK;
    }

    Inner inner_;
    IUnknown* outer_;
    afino::Engine engine_;
    afino::Settings wanted_;
    bool alone_ = false;
    Link link_;
    std::wstring output_ = L"GERAL";
    uint64_t ticksPerSecond_ = 1;
    uint32_t seen_ = 0;
    UINT32 channels_ = 0, maxFrames_ = 0;
    bool initialized_ = false, locked_ = false;
};

struct Factory final : IClassFactory {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out = sameGuid(iid, kIidUnknown) || sameGuid(iid, kIidClassFactory) ? this : nullptr;
        return *out ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer && !sameGuid(iid, kIidUnknown)) return CLASS_E_NOAGGREGATION;
        Effect* effect = new (std::nothrow) Effect(outer);
        if (!effect) return E_OUTOFMEMORY;
        const HRESULT hr = effect->inner()->QueryInterface(iid, out);
        effect->inner()->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        lock ? ++g_objects : --g_objects;
        return S_OK;
    }
};
Factory g_factory;

}  // namespace

extern "C" HRESULT STDMETHODCALLTYPE DllGetClassObject(REFCLSID clsid, REFIID iid, void** out) {
    if (!out) return E_POINTER;
    *out = nullptr;
    return sameGuid(clsid, CLSID_Engine) ? g_factory.QueryInterface(iid, out) : CLASS_E_CLASSNOTAVAILABLE;
}

extern "C" HRESULT STDMETHODCALLTYPE DllCanUnloadNow() { return g_objects == 0 ? S_OK : S_FALSE; }

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module);
    return TRUE;
}
