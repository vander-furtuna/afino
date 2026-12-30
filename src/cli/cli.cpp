// command line tool for the engine: test, install, measure and remove
#include "../core/presets.h"
#include "../windows/system.h"
#include <conio.h>
#include <propsys.h>
#include <propidl.h>
#include <psapi.h>
#include <array>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

namespace {

wstring toolFolder() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    const wstring s(p, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

int list() {
    const auto all = outputs();
    if (all.empty()) { puts("Nenhuma saída de som ativa."); return 1; }
    for (size_t i = 0; i < all.size(); ++i) {
        printf("%zu. %s%s\n   %s\n", i + 1, utf8(all[i].name).c_str(), all[i].isDefault ? "  (padrão)" : "", slotText(bestSlot(all[i].guid)));
        Key k;
        DWORD v = 0;
        if (k.read(fxPath(all[i].guid)) && k.number(kSysFxOff, v) && v) puts("   Atenção: os aprimoramentos de áudio desta saída estão desligados no Windows.");
    }
    return 0;
}

int install(int number) {
    const auto all = outputs();
    if (number < 1 || number > static_cast<int>(all.size())) { puts("Escolha um número da lista. Veja com: afino-teste listar"); return 1; }
    Key existing, old, app;
    if (existing.read(place.state)) { puts("O motor já está instalado. Remova antes com: afino-teste remover"); return 1; }
    if (app.read(kAppState)) { puts("O Afino já está instalado neste computador. Desinstale antes de usar esta ferramenta."); return 1; }
    if (old.read(kOldState)) { puts("A versão anterior ainda está instalada. Na pasta dela, rode antes: prototipo remover"); return 1; }
    const Output& o = all[number - 1];
    const Slot best = bestSlot(o.guid);
    if (best != Slot::Single && best != Slot::List) { printf("%s: %s\n", utf8(o.name).c_str(), slotText(best)); return 1; }
    Key protection;
    DWORD off = 0;
    const bool alreadyOff = protection.read(kAudio) && protection.number(kProtected, off) && off == 1;
    printf("Saída: %s\n\nIsto vai:\n - parar o som algumas vezes, por até um minuto no total\n%s - colocar o motor nesta saída e conferir se o Windows usa ele\n\nPara desfazer tudo: afino-teste remover\n\nDigite SIM para continuar: ", utf8(o.name).c_str(),
           alreadyOff ? " - manter como está a proteção de áudio do Windows, que já estava desligada (DisableProtectedAudioDG)\n"
                      : " - desligar uma proteção de áudio do Windows (DisableProtectedAudioDG)\n   Programas com som protegido podem ficar sem som até você remover\n");
    char answer[16] = {};
    if (!fgets(answer, sizeof answer, stdin) || (strcmp(answer, "SIM\n") && strcmp(answer, "SIM\r\n"))) { puts("Nada foi alterado."); return 1; }

    AudioServices services;
    if (!services.stop()) {
        services.start();
        puts("Não consegui parar o serviço de som. Nada foi alterado.");
        return 1;
    }
    const wstring dll = place.folder + L"\\motor.dll";
    bool ok = false;
    {
        Key state, audio;
        DWORD before = 2;
        ok = state.write(place.state) == ERROR_SUCCESS && audio.write(kAudio) == ERROR_SUCCESS;
        if (ok) audio.number(kProtected, before);
        ok = ok && state.setNumber(L"ProtecaoAntes", before) == ERROR_SUCCESS;
        ok = ok && (CreateDirectoryW(place.folder.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS);
        ok = ok && CopyFileW((toolFolder() + L"\\motor.dll").c_str(), dll.c_str(), FALSE);
        ok = ok && registerEffect(dll) && audio.setNumber(kProtected, 1) == ERROR_SUCCESS;
    }
    const int working = ok ? tryStages(o.guid, services, ok) : 0;
    if (!working) {
        puts(ok ? "\nNenhuma etapa funcionou. Desfazendo." : "\nAlgo falhou. Desfazendo.");
        services.stop();
        const bool clean = cleanUp();
        const bool back = services.start();
        puts(clean ? "Tudo voltou ao que era." : "Rode: afino-teste remover");
        if (!back) puts("O serviço de som não voltou. Reinicie o computador.");
        return 1;
    }
    puts("\nInstalado, no preset Plano: o som não muda até você escolher outro.\nPara ouvir os presets: afino-teste ouvir");
    return 0;
}

int removeAll() {
    AudioServices services;
    if (!services.stop()) { services.start(); puts("Não consegui parar o serviço de som. Nada foi alterado."); return 1; }
    const bool ok = cleanUp();
    const bool back = services.start();
    puts(ok ? "Removido. Nenhum arquivo ou chave do motor ficou." : "A remoção ficou incompleta. Rode o mesmo comando de novo.");
    if (!back) puts("O serviço de som não voltou sozinho. Reinicie o computador.");
    return ok && back ? 0 : 1;
}

// ---- test without installing
struct TestFormat final : IAudioMediaType {
    WAVEFORMATEXTENSIBLE f{};
    TestFormat(DWORD rate, WORD channels) {
        f.Format = {WAVE_FORMAT_EXTENSIBLE, channels, rate, rate * channels * 4, static_cast<WORD>(channels * 4), 32, 22};
        f.Samples.wValidBitsPerSample = 32;
        f.SubFormat = kSubtypeFloat;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL* b) override { *b = FALSE; return S_OK; }
    HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType*, DWORD*) override { return E_NOTIMPL; }
    const WAVEFORMATEX* STDMETHODCALLTYPE GetAudioFormat() override { return &f.Format; }
    HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UncompressedAudioFormat*) override { return E_NOTIMPL; }
};

// stands in for the output that windows describes to the engine
struct TestOutput final : IPropertyStore {
    wstring name;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetCount(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetAt(DWORD, PROPERTYKEY*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetValue(REFPROPERTYKEY, PROPVARIANT* v) override {
        v->pwszVal = static_cast<LPWSTR>(CoTaskMemAlloc((name.size() + 1) * 2));
        if (!v->pwszVal) return E_OUTOFMEMORY;
        memcpy(v->pwszVal, name.c_str(), (name.size() + 1) * 2);
        v->vt = VT_LPWSTR;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetValue(REFPROPERTYKEY, REFPROPVARIANT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Commit() override { return E_NOTIMPL; }
};

double expectedDb(const afino::Settings& s, double hz, double rate) {
    double db = s.preDb;
    for (uint32_t i = 0; i < s.count; ++i) {
        afino::Band b = s.bands[i];
        if (afino::fit(b, rate)) db += afino::responseDb(afino::design(b, rate), hz, rate);
    }
    return db;
}

int test() {
    HMODULE dll = LoadLibraryW((toolFolder() + L"\\motor.dll").c_str());
    if (!dll) { puts("FALHOU: motor.dll não abriu. Ela precisa estar na mesma pasta."); return 1; }
    using Get = HRESULT(STDMETHODCALLTYPE*)(REFCLSID, REFIID, void**);
    auto get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(dll, "DllGetClassObject")));
    IClassFactory* factory = nullptr;
    if (!get || FAILED(get(CLSID_Engine, kIidClassFactory, reinterpret_cast<void**>(&factory)))) { puts("FALHOU: o motor não respondeu."); return 1; }
    TestOutput output;
    output.name = L"TESTE-" + std::to_wstring(GetCurrentProcessId());
    Link link;
    if (!link.open(output.name)) { puts("FALHOU: sem memória compartilhada."); return 1; }
    struct { UINT32 size; CLSID clsid; IPropertyStore* endpoint; void* rest[8]; } start{sizeof start, CLSID_Engine, &output, {}};
    static_assert(offsetof(decltype(start), endpoint) == 24);
    double worst = 0;
    int runs = 0;
    for (DWORD rate : {44100u, 48000u, 96000u}) {
        TestFormat format(rate, 2);
        const UINT32 block = rate / 100;
        std::vector<float> buffer(block * 2);
        IAudioProcessingObject* apo = nullptr;
        IAudioProcessingObjectConfiguration* config = nullptr;
        IAudioProcessingObjectRT* rt = nullptr;
        IAudioMediaType* supported = nullptr;
        ApoConnectionDescriptor d{0, reinterpret_cast<UINT_PTR>(buffer.data()), block, &format, 0};
        ApoConnectionDescriptor* pd = &d;
        if (FAILED(factory->CreateInstance(nullptr, kIidApo, reinterpret_cast<void**>(&apo))) || FAILED(apo->QueryInterface(kIidApoConfig, reinterpret_cast<void**>(&config))) ||
            FAILED(apo->QueryInterface(kIidApoRt, reinterpret_cast<void**>(&rt))) || FAILED(apo->Initialize(sizeof start, reinterpret_cast<BYTE*>(&start))) ||
            apo->IsInputFormatSupported(nullptr, &format, &supported) != S_OK || FAILED(config->LockForProcess(1, &pd, 1, &pd))) { puts("FALHOU: o motor recusou a preparação."); return 1; }
        // the presets change while the engine plays, as they will in the app
        for (const auto& preset : afino::factoryPresets()) {
            const afino::Settings s = afino::build(preset.bands, {});
            link->settings.write(s);
            for (double hz : {30.0, 105.0, 1000.0, 8000.0}) {
                double re = 0, im = 0;
                const UINT32 total = block * 40;
                for (UINT32 at = 0; at < total; at += block) {
                    for (UINT32 i = 0; i < block; ++i) buffer[i * 2] = buffer[i * 2 + 1] = static_cast<float>(0.25 * std::sin(2 * 3.14159265358979323846 * hz * (at + i) / rate));
                    ApoConnectionProperty p{reinterpret_cast<UINT_PTR>(buffer.data()), block, kBufferValid, 0};
                    ApoConnectionProperty* pp = &p;
                    rt->APOProcess(1, &pp, 1, &pp);
                    if (at >= total / 2)
                        for (UINT32 i = 0; i < block; ++i) {
                            const double w = 2 * 3.14159265358979323846 * hz * (at + i) / rate;
                            re += buffer[i * 2 + 1] * std::cos(w);
                            im += buffer[i * 2 + 1] * std::sin(w);
                        }
                }
                const double error = std::fabs(20 * std::log10(2 * std::sqrt(re * re + im * im) / (total / 2.0) / 0.25) - expectedDb(s, hz, rate));
                if (!(error <= worst)) worst = error;
                ++runs;
            }
        }
        config->UnlockForProcess();
        rt->Release(); config->Release(); apo->Release();
    }
    // the meters: each side on its own, and what the limiter had to hold
    bool levels = true;
    {
        TestFormat format(48000, 2);
        std::vector<float> buffer(960);
        IAudioProcessingObject* apo = nullptr;
        IAudioProcessingObjectConfiguration* config = nullptr;
        IAudioProcessingObjectRT* rt = nullptr;
        ApoConnectionDescriptor d{0, reinterpret_cast<UINT_PTR>(buffer.data()), 480, &format, 0};
        ApoConnectionDescriptor* pd = &d;
        link->settings.write({});
        if (FAILED(factory->CreateInstance(nullptr, kIidApo, reinterpret_cast<void**>(&apo))) || FAILED(apo->QueryInterface(kIidApoConfig, reinterpret_cast<void**>(&config))) ||
            FAILED(apo->QueryInterface(kIidApoRt, reinterpret_cast<void**>(&rt))) || FAILED(apo->Initialize(sizeof start, reinterpret_cast<BYTE*>(&start))) || FAILED(config->LockForProcess(1, &pd, 1, &pd))) { puts("FALHOU: o motor recusou a preparação."); return 1; }
        const auto close = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
        for (const auto& [left, right, most, held] : {std::array{0.5f, 0.25f, 0.5f, 0.0f}, std::array{2.0f, 1.0f, 1.0f, 0.5f}}) {
            for (float* one : {&buffer[0], &buffer[1]}) for (int i = 0; i < 480; ++i) one[i * 2] = one == &buffer[0] ? left : right;
            for (auto* old : {&link->peakLeft, &link->peakRight, &link->held}) old->store(0);
            ApoConnectionProperty p{reinterpret_cast<UINT_PTR>(buffer.data()), 480, kBufferValid, 0};
            ApoConnectionProperty* pp = &p;
            rt->APOProcess(1, &pp, 1, &pp);
            levels = levels && close(link->peakLeft, most) && close(link->peakRight, right * (1 - held)) && close(link->held, held);
        }
        config->UnlockForProcess();
        rt->Release(); config->Release(); apo->Release();
    }
    // a preset that belongs to the app stops when the app stops saying it is alive
    bool alive = true;
    {
        TestFormat format(48000, 2);
        std::vector<float> buffer(960);
        IAudioProcessingObject* apo = nullptr;
        IAudioProcessingObjectConfiguration* config = nullptr;
        IAudioProcessingObjectRT* rt = nullptr;
        ApoConnectionDescriptor d{0, reinterpret_cast<UINT_PTR>(buffer.data()), 480, &format, 0};
        ApoConnectionDescriptor* pd = &d;
        if (FAILED(factory->CreateInstance(nullptr, kIidApo, reinterpret_cast<void**>(&apo))) || FAILED(apo->QueryInterface(kIidApoConfig, reinterpret_cast<void**>(&config))) ||
            FAILED(apo->QueryInterface(kIidApoRt, reinterpret_cast<void**>(&rt))) || FAILED(apo->Initialize(sizeof start, reinterpret_cast<BYTE*>(&start))) || FAILED(config->LockForProcess(1, &pd, 1, &pd))) { puts("FALHOU: o motor recusou a preparação."); return 1; }
        afino::Settings s;
        s.preDb = -20;
        s.owned = 1;
        for (const bool appOpen : {true, false, true}) {
            link->heartbeat = appOpen ? awakeTime() : awakeTime() - kAliveFor - 1000;
            if (appOpen) link->settings.write(s);
            for (int i = 0; i < 20; ++i) {
                for (float& x : buffer) x = 0.25f;
                ApoConnectionProperty p{reinterpret_cast<UINT_PTR>(buffer.data()), 480, kBufferValid, 0};
                ApoConnectionProperty* pp = &p;
                rt->APOProcess(1, &pp, 1, &pp);
            }
            alive = alive && std::fabs(buffer[959] - (appOpen ? 0.025f : 0.25f)) < 0.0005f;
        }
        config->UnlockForProcess();
        rt->Release(); config->Release(); apo->Release();
    }
    const bool ok = worst < 0.1 && alive && levels;
    printf("%s: %zu presets, %d medidas, maior erro de %.3f dB (limite 0,1).\nQuando o app fecha, o som original volta: %s.\nOs medidores conferem: %s.\nNada foi instalado.\n", ok ? "PASSOU" : "FALHOU", afino::factoryPresets().size(), runs, worst, alive ? "sim" : "não", levels ? "sim" : "não");
    return ok ? 0 : 1;
}

// ---- the output that has the engine
wstring installedOutput(int* stage = nullptr) {
    Key state;
    if (!state.read(place.state)) return L"";
    for (DWORD i = 0;; ++i) {
        wchar_t name[256];
        DWORD n = 256, type = 0;
        if (RegEnumValueW(state.h, i, name, &n, nullptr, &type, nullptr, nullptr) != ERROR_SUCCESS) return L"";
        DWORD flags = 0;
        if (name[0] == L'{' && state.number(name, flags)) {
            if (stage) *stage = flags >> 8;
            return name;
        }
    }
}

// one door to the engine, whether or not windows told it which output it is on
struct Remote {
    wstring output = upper(installedOutput());
    Link own, general;
    bool open() { return !output.empty() && own.open(output) && general.open(L"GERAL"); }
    Shared* active() const { return own->version || !general->version ? own.get() : general.get(); }
    bool send(const afino::Settings& s) {
        Key state;
        if (state.write(place.state) != ERROR_SUCCESS) return false;
        std::vector<BYTE> bytes(sizeof s);
        memcpy(bytes.data(), &s, sizeof s);
        const bool ok = state.setRaw(L"Ajuste " + output, REG_BINARY, bytes) == ERROR_SUCCESS && state.setRaw(L"Ajuste GERAL", REG_BINARY, bytes) == ERROR_SUCCESS;
        own->settings.write(s);
        general->settings.write(s);
        return ok;
    }
};

// ---- memory, processor and proof
double audioMemory(HANDLE p) {
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    return GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m) ? m.PrivateUsage / 1048576.0 : 0;
}

int measure(int seconds) {
    enablePrivilege(L"SeDebugPrivilege");
    const DWORD pid = audioProcess();
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid) : nullptr;
    if (!p) { puts("Toque uma música antes de medir."); return 1; }
    const auto cpu = [&] {
        FILETIME a, b, k, u;
        GetProcessTimes(p, &a, &b, &k, &u);
        const auto n = [](FILETIME t) { return (static_cast<ULONGLONG>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        return n(k) + n(u);
    };
    Remote remote;
    Shared* s = remote.open() ? remote.active() : nullptr;
    LARGE_INTEGER frequency, t0, t1;
    QueryPerformanceFrequency(&frequency);
    const uint64_t frames0 = s ? s->frames.load() : 0, busy0 = s ? s->busyTicks.load() : 0;
    const double in0 = s ? s->inputEnergy.load() : 0, out0 = s ? s->outputEnergy.load() : 0, memory0 = audioMemory(p);
    if (s) s->slowestMicros = 0;
    printf("Medindo por %d segundos. Deixe o som tocando.\n", seconds);
    const ULONGLONG cpu0 = cpu();
    QueryPerformanceCounter(&t0);
    double highest = memory0;
    DWORD exitCode = STILL_ACTIVE;
    for (int i = 0; i < seconds && exitCode == STILL_ACTIVE; ++i) {
        Sleep(1000);
        highest = std::fmax(highest, audioMemory(p));
        GetExitCodeProcess(p, &exitCode);
        if (seconds > 30) printf("\r%d de %d s ", i + 1, seconds);
    }
    if (seconds > 30) printf("\r                  \r");
    QueryPerformanceCounter(&t1);
    const double elapsed = static_cast<double>(t1.QuadPart - t0.QuadPart) / frequency.QuadPart;
    if (exitCode != STILL_ACTIVE) puts("ATENÇÃO: o serviço de som reiniciou no meio da medida.");
    printf("Memória do audiodg: %.1f MB no início, %.1f MB no fim, %.1f MB no máximo\n", memory0, audioMemory(p), highest);
    printf("Processador do audiodg: %.2f%% de um núcleo\n", (cpu() - cpu0) / (elapsed * 1e7) * 100);
    CloseHandle(p);
    if (!s) { puts("O motor não está instalado."); return 0; }
    printf("Motor: DLL %s, criado %u, preparado %u, recusado %u\n", engineLoaded(audioProcess()) == 1 ? "carregada" : "não encontrada", s->created.load(), s->prepared.load(), s->refused.load());
    if (s->refused) printf("Último formato recusado: tipo %u, %u bits\n", s->refusedTag.load(), s->refusedBits.load());
    if (!s->rate) { puts("Nenhum som passou pelo motor ainda."); return 1; }
    printf("Formato: %u Hz, %u canais, saída %s\n", s->rate.load(), s->channels.load(), s == remote.own.get() ? "reconhecida" : "não reconhecida");
    printf("Som que passou pelo motor: %.1f s de %.1f s\n", static_cast<double>(s->frames - frames0) / s->rate, elapsed);
    printf("Só o motor: %.3f%% de um núcleo, bloco mais lento de %.2f ms\n", static_cast<double>(s->busyTicks - busy0) / frequency.QuadPart / elapsed * 100, s->slowestMicros / 1000.0);
    const double in = s->inputEnergy - in0, out = s->outputEnergy - out0;
    if (in > 0 && out > 0) printf("Mudança de volume feita pelo motor: %+.1f dB\n", 10 * std::log10(out / in));
    if (s->lowestGainMilli && s->lowestGainMilli < 1000) printf("Limitador: segurou até %.1f dB\n", 20 * std::log10(s->lowestGainMilli / 1000.0));
    return 0;
}

int showState() {
    int stage = 0;
    const wstring guid = installedOutput(&stage);
    if (guid.empty()) { puts("O motor não está instalado."); return 1; }
    const int r = measure(5);
    for (const auto& o : outputs()) if (sameText(o.guid, guid)) printf("Saída: %s%s, etapa \"%s\"\n", utf8(o.name).c_str(), o.isDefault ? " (padrão)" : "", stageText(stage));
    Key k;
    if (k.read(fxPath(guid)))
        for (int n = 1; n <= 20; ++n)
            for (const auto& t : k.texts(fx(n))) printf("  %d: %s%s\n", n, utf8(t).c_str(), sameText(t, kClsidText) ? "  <- motor" : "");
    return r;
}

// ---- listening
int listen() {
    Remote remote;
    if (!remote.open()) { puts("O motor não está instalado. Use antes: afino instalar NUMERO"); return 1; }
    const auto& presets = afino::factoryPresets();
    const int count = static_cast<int>(presets.size());
    int chosen = 0;
    afino::Mix mix;
    bool on = true;
    puts("Deixe a música tocando.\n\n"
         "  cima e baixo         troca o preset\n"
         "  esquerda e direita   força do preset\n"
         "  1 2   graves    3 4   médios    5 6   agudos\n"
         "  0                    volta força e tom ao normal\n"
         "  ENTER                liga e desliga, para comparar\n"
         "  S                    sai\n");
    for (;;) {
        const afino::Settings s = afino::build(presets[chosen].bands, mix, on);
        if (!remote.send(s)) { puts("\nNão consegui guardar o ajuste."); return 1; }
        const uint64_t before = remote.active()->frames;
        printf("\r\x1b[K%2d. %s (%s)  força %.0f%%  graves %+.0f  médios %+.0f  agudos %+.0f  volume %.1f dB  %s", chosen + 1, presets[chosen].name.c_str(), presets[chosen].use.c_str(), mix.strength, mix.bass, mix.mid,
               mix.treble, s.preDb, on ? "LIGADO" : "DESLIGADO");
        fflush(stdout);
        Sleep(150);
        if (remote.active()->frames == before) printf("  [sem som no motor]");
        fflush(stdout);
        const auto step = [](float& v, float by, float low, float high) { v = std::fmin(high, std::fmax(low, v + by)); };
        const int key = _getwch();
        if (key == 0 || key == 0xE0) {
            const int arrow = _getwch();
            if (arrow == 72) chosen = (chosen + count - 1) % count;
            if (arrow == 80) chosen = (chosen + 1) % count;
            if (arrow == 75) step(mix.strength, -10, 0, 100);
            if (arrow == 77) step(mix.strength, 10, 0, 100);
        } else if (key == L'\r') on = !on;
        else if (key == L'1') step(mix.bass, -1, -12, 12);
        else if (key == L'2') step(mix.bass, 1, -12, 12);
        else if (key == L'3') step(mix.mid, -1, -12, 12);
        else if (key == L'4') step(mix.mid, 1, -12, 12);
        else if (key == L'5') step(mix.treble, -1, -12, 12);
        else if (key == L'6') step(mix.treble, 1, -12, 12);
        else if (key == L'0') mix = {};
        else if (key == L's' || key == L'S' || key == 3 || key == 27) break;
    }
    puts("\n\nO ajuste continua valendo.");
    return 0;
}

int importFile(const wchar_t* path) {
    Remote remote;
    if (!remote.open()) { puts("O motor não está instalado. Use antes: afino instalar NUMERO"); return 1; }
    FILE* f = _wfopen(path, L"rb");
    if (!f) { puts("Não achei esse arquivo."); return 1; }
    std::string text(65536, 0);
    text.resize(fread(text.data(), 1, text.size(), f));
    fclose(f);
    const afino::Imported r = afino::parseText(text);
    if (r.bands.empty()) { puts("Não achei nenhum filtro que eu entenda nesse arquivo."); return 1; }
    afino::Settings s = afino::build(r.bands, {});
    // the lower of the two volumes is the safe one
    if (r.hasPre) s.preDb = std::fmin(s.preDb, r.preDb);
    if (!remote.send(s)) { puts("Não consegui guardar o ajuste."); return 1; }
    printf("Aplicado: %zu filtros, volume %.1f dB.\n", r.bands.size(), s.preDb);
    if (r.skipped) printf("Linhas que não usei: %d\n", r.skipped);
    return 0;
}

// ---- picture of everything the prototype touches, to compare before and after
void dump(FILE* f, const wstring& path, int depth) {
    Key k;
    if (!k.read(path)) { fprintf(f, "[%s] não existe\n", utf8(path).c_str()); return; }
    fprintf(f, "[%s]\n", utf8(path).c_str());
    std::vector<wchar_t> name(16384);
    for (DWORD i = 0;; ++i) {
        DWORD n = static_cast<DWORD>(name.size());
        if (RegEnumValueW(k.h, i, name.data(), &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        // windows writes the time here whenever the sound service starts
        if (sameText(name.data(), L"{c4f6b0fa-fd32-4c99-8050-8f8a193a7e48},3")) continue;
        DWORD type = 0;
        std::vector<BYTE> d;
        k.value(name.data(), type, d);
        fprintf(f, "%s = %lu:", utf8(name.data()).c_str(), type);
        for (BYTE b : d) fprintf(f, "%02x", b);
        fputc('\n', f);
    }
    if (depth) for (const auto& c : k.children()) dump(f, path + L"\\" + c, depth - 1);
}
int snapshot(const wchar_t* file) {
    FILE* f = _wfopen(file, L"wb");
    if (!f) { puts("Não consegui criar o arquivo."); return 1; }
    dump(f, kAudio, 0);
    dump(f, kClassKey, 2);
    dump(f, kApoKey, 1);
    dump(f, place.state, 1);
    dump(f, kAppState, 1);
    dump(f, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Afino", 0);
    Key root;
    if (root.read(kRender)) for (const auto& g : root.children()) dump(f, fxPath(g), 2);
    fprintf(f, "pasta: %s\n", GetFileAttributesW(place.folder.c_str()) == INVALID_FILE_ATTRIBUTES ? "não existe" : "existe");
    fprintf(f, "pasta do app: %s\n", GetFileAttributesW((programFiles() + L"\\Afino").c_str()) == INVALID_FILE_ATTRIBUTES ? "não existe" : "existe");
    HKEY run = nullptr;
    const bool starts = RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &run) == ERROR_SUCCESS &&
                        RegQueryValueExW(run, L"Afino", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    if (run) RegCloseKey(run);
    fprintf(f, "abre com o Windows: %s\n", starts ? "sim" : "não");
    fclose(f);
    puts("Foto salva.");
    return 0;
}

int help() {
    puts("Motor do Afino, versão de teste 5\n\n"
         "  afino-teste testar              confere os presets, sem instalar nada\n"
         "  afino-teste listar              mostra as saídas de som\n"
         "  afino-teste foto ARQUIVO        guarda o estado atual, para comparar depois\n\n"
         "Como administrador:\n"
         "  afino-teste instalar NUMERO     coloca o motor numa saída\n"
         "  afino-teste ouvir               troca presets e ajustes com a música tocando\n"
         "  afino-teste importar ARQUIVO    usa um texto do Equalizer APO ou do AutoEq\n"
         "  afino-teste estado              mostra se o Windows está usando o motor\n"
         "  afino-teste medir [SEGUNDOS]    memória, processador e tempo do motor\n"
         "  afino-teste remover             tira tudo");
    return 0;
}

}  // namespace

namespace {

int run(int argc, wchar_t** argv) {
    place = {kTestState, programFiles() + L"\\Afino teste", {L"motor.dll"}, [](const std::string& text) { puts(text.c_str()); }};
    const wstring cmd = argc > 1 ? argv[1] : L"";
    if (cmd == L"testar") return test();
    if (cmd == L"listar") return list();
    if (cmd == L"foto" && argc > 2) return snapshot(argv[2]);
    bool known = false;
    for (const wchar_t* c : {L"instalar", L"ouvir", L"importar", L"estado", L"medir", L"remover"}) known = known || cmd == c;
    if (!known || (cmd == L"importar" && argc < 3)) return help();
    if (!isAdmin()) { puts("Abra o terminal como administrador e tente de novo."); return 1; }
    if (cmd == L"ouvir") return listen();
    if (cmd == L"importar") return importFile(argv[2]);
    if (cmd == L"estado") return showState();
    if (cmd == L"medir") {
        const int seconds = argc > 2 ? _wtoi(argv[2]) : 60;
        return measure(seconds >= 5 && seconds <= 7200 ? seconds : 60);
    }
    if (!enablePrivilege(L"SeBackupPrivilege") || !enablePrivilege(L"SeRestorePrivilege")) { puts("Sem as permissões necessárias. Nada foi alterado."); return 1; }
    return cmd == L"remover" ? removeAll() : install(argc > 2 ? _wtoi(argv[2]) : 0);
}

}  // namespace

extern "C" int wmain(int argc, wchar_t** argv) {
    const UINT before = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    const bool console = GetConsoleMode(out, &mode);
    if (console) SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const int r = run(argc, argv);
    fflush(stdout);
    if (console) SetConsoleMode(out, mode);
    SetConsoleOutputCP(before);
    return r;
}
