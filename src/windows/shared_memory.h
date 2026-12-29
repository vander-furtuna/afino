// memory shared between the engine and the command line tool, one per output
#pragma once
#include "../core/settings.h"
#include <windows.h>
#include <sddl.h>
#include <string>

inline constexpr wchar_t kTestState[] = L"SOFTWARE\\AfinoTeste";
inline constexpr wchar_t kAppState[] = L"SOFTWARE\\Afino";

struct Shared {
    afino::Mailbox settings;
    std::atomic<uint32_t> version, created, prepared, refused, rate, channels, refusedTag, refusedBits, slowestMicros, lowestGainMilli;
    std::atomic<uint64_t> frames, busyTicks;
    std::atomic<double> inputEnergy, outputEnergy;
    std::atomic<uint64_t> heartbeat;  // when the app last said it is alive
    // the highest since they were last read; who reads puts them back to zero
    std::atomic<float> peakLeft, peakRight, held;  // held is how much the limiter took away, from 0 to 1
};
static_assert(sizeof(Shared) <= 4096 && std::atomic<float>::is_always_lock_free);

// if the reader took the old one in the meantime, what is being said now is already the highest
inline void raisePeak(std::atomic<float>& highest, float now) {
    float before = highest.load(std::memory_order_relaxed);
    if (now > before && !highest.compare_exchange_strong(before, now, std::memory_order_relaxed)) highest.store(now, std::memory_order_relaxed);
}
static_assert(std::atomic<double>::is_always_lock_free && std::atomic<uint64_t>::is_always_lock_free);

// milliseconds since the computer started, without counting sleep
inline uint64_t awakeTime() {
    ULONGLONG t = 0;
    QueryUnbiasedInterruptTime(&t);
    return t / 10000;
}
inline constexpr uint64_t kAliveFor = 6000;

class Link {
public:
    Link() = default;
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;
    ~Link() { close(); }
    void close() {
        if (view_) UnmapViewOfFile(view_);
        if (map_) CloseHandle(map_);
        view_ = nullptr;
        map_ = nullptr;
    }
    // either side may come first, so both know how to create it
    bool open(const std::wstring& output, bool create = true) {
        if (view_) return true;
        const bool test = output.compare(0, 5, L"TESTE") == 0;
        const std::wstring name = (test ? L"Local\\AfinoMotor-" : L"Global\\AfinoMotor-") + output;
        map_ = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name.c_str());
        if (!map_ && create) {
            // windows itself, the audio service and administrators; whoever is using the computer can send settings
            SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, FALSE};
            if (!test && !ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;SY)(A;;GA;;;LS)(A;;GA;;;BA)(A;;0x7;;;IU)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, nullptr)) return false;
            map_ = CreateFileMappingW(INVALID_HANDLE_VALUE, test ? nullptr : &sa, PAGE_READWRITE, 0, sizeof(Shared), name.c_str());
            if (sa.lpSecurityDescriptor) LocalFree(sa.lpSecurityDescriptor);
        }
        if (map_) view_ = static_cast<Shared*>(MapViewOfFile(map_, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Shared)));
        if (!view_) close();
        return view_ != nullptr;
    }
    Shared* get() const { return view_; }
    Shared* operator->() const { return view_; }

private:
    HANDLE map_ = nullptr;
    Shared* view_ = nullptr;
};

// the copy in the registry survives when the audio service restarts
inline bool loadSettings(const std::wstring& output, afino::Settings& s) {
    afino::Settings got;
    DWORD size = sizeof got, type = 0;
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kTestState, 0, KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false;
    const LSTATUS e = RegQueryValueExW(k, (L"Ajuste " + output).c_str(), nullptr, &type, reinterpret_cast<BYTE*>(&got), &size);
    RegCloseKey(k);
    if (e != ERROR_SUCCESS || type != REG_BINARY || size != sizeof got || !afino::sanitize(got)) return false;
    s = got;
    return true;
}
