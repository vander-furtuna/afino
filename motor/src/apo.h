// audio processing object interfaces, written from the public windows metadata
#pragma once
#include <windows.h>
#include <mmreg.h>
#include <unknwn.h>

// {5DE68C57-4CDD-49FB-BAF7-BE72DCC82C9B}
inline constexpr GUID CLSID_Motor = {0x5de68c57, 0x4cdd, 0x49fb, {0xba, 0xf7, 0xbe, 0x72, 0xdc, 0xc8, 0x2c, 0x9b}};
inline constexpr wchar_t kClsidText[] = L"{5DE68C57-4CDD-49FB-BAF7-BE72DCC82C9B}";
inline constexpr wchar_t kEffectName[] = L"Equalizador (prototipo)";

inline constexpr HRESULT kApoAlreadyInitialized = static_cast<HRESULT>(0x887D0001);
inline constexpr HRESULT kApoNotInitialized = static_cast<HRESULT>(0x887D0002);
inline constexpr HRESULT kApoFormatNotSupported = static_cast<HRESULT>(0x887D0003);
inline constexpr HRESULT kApoAlreadyUnlocked = static_cast<HRESULT>(0x887D0006);
inline constexpr HRESULT kApoConnectionCount = static_cast<HRESULT>(0x887D0007);
inline constexpr HRESULT kApoLocked = static_cast<HRESULT>(0x887D000A);

struct UncompressedAudioFormat {
    GUID formatType;
    DWORD samplesPerFrame, bytesPerSampleContainer, validBitsPerSample;
    FLOAT framesPerSecond;
    DWORD channelMask;
};

struct IAudioMediaType : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL*) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType*, DWORD*) = 0;
    virtual const WAVEFORMATEX* STDMETHODCALLTYPE GetAudioFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UncompressedAudioFormat*) = 0;
};

enum ApoBufferFlags : int { kBufferInvalid = 0, kBufferValid = 1, kBufferSilent = 2 };

struct ApoConnectionDescriptor {
    int type;
    UINT_PTR buffer;
    UINT32 maxFrameCount;
    IAudioMediaType* format;
    UINT32 signature;
};

struct ApoConnectionProperty {
    UINT_PTR buffer;
    UINT32 validFrameCount;
    ApoBufferFlags flags;
    UINT32 signature;
};

struct ApoRegProperties {
    CLSID clsid;
    int flags;
    WCHAR friendlyName[256];
    WCHAR copyright[256];
    UINT32 majorVersion, minorVersion;
    UINT32 minInput, maxInput, minOutput, maxOutput, maxInstances, numInterfaces;
    IID interfaces[1];
};

struct IAudioProcessingObject : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetLatency(LONGLONG*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRegistrationProperties(ApoRegProperties**) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(UINT32, BYTE*) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsInputFormatSupported(IAudioMediaType*, IAudioMediaType*, IAudioMediaType**) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(IAudioMediaType*, IAudioMediaType*, IAudioMediaType**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32*) = 0;
};

struct IAudioProcessingObjectConfiguration : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE LockForProcess(UINT32, ApoConnectionDescriptor**, UINT32, ApoConnectionDescriptor**) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnlockForProcess() = 0;
};

struct IAudioProcessingObjectRT : IUnknown {
    virtual void STDMETHODCALLTYPE APOProcess(UINT32, ApoConnectionProperty**, UINT32, ApoConnectionProperty**) = 0;
    virtual UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32) = 0;
    virtual UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32) = 0;
};

struct IAudioSystemEffects : IUnknown {};

inline constexpr GUID kIidApo = {0xfd7f2b29, 0x24d0, 0x4b5c, {0xb1, 0x77, 0x59, 0x2c, 0x39, 0xf9, 0xca, 0x10}};
inline constexpr GUID kIidApoConfig = {0x0e5ed805, 0xaba6, 0x49c3, {0x8f, 0x9a, 0x2b, 0x8c, 0x88, 0x9c, 0x4f, 0xa8}};
inline constexpr GUID kIidApoRt = {0x9e1d6a6d, 0xddbc, 0x4e95, {0xa4, 0xc7, 0xad, 0x64, 0xba, 0x37, 0x84, 0x6c}};
inline constexpr GUID kIidEffects = {0x5fa00f27, 0xadd6, 0x499a, {0x8a, 0x9d, 0x6b, 0x98, 0x52, 0x1f, 0xa7, 0x5b}};
inline constexpr GUID kIidUnknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
inline constexpr GUID kIidClassFactory = {1, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
inline constexpr GUID kSubtypeFloat = {3, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
