// numbers the engine shares with the command line tool, to prove that sound went through it
#pragma once
#include <windows.h>
#include <sddl.h>
#include <atomic>

struct Proof {
    std::atomic<UINT32> version, original, created, prepared, refused, rate, channels, refusedTag, refusedBits;
    std::atomic<UINT64> frames;
    std::atomic<double> inputEnergy, outputEnergy;
};
static_assert(std::atomic<double>::is_always_lock_free && std::atomic<UINT64>::is_always_lock_free);

class ProofLink {
public:
    ProofLink() = default;
    ProofLink(const ProofLink&) = delete;
    ProofLink& operator=(const ProofLink&) = delete;
    ~ProofLink() {
        if (view_) UnmapViewOfFile(view_);
        if (map_) CloseHandle(map_);
    }
    // either side may come first, so both know how to create it
    bool open(bool create) {
        if (view_) return true;
        constexpr wchar_t name[] = L"Global\\AfinoPrototipoProva";
        map_ = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
        if (!map_ && create) {
            // system, audio service and administrators only
            SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, FALSE};
            if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;SY)(A;;GA;;;LS)(A;;GA;;;BA)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, nullptr)) return false;
            map_ = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(Proof), name);
            LocalFree(sa.lpSecurityDescriptor);
        }
        if (map_) view_ = static_cast<Proof*>(MapViewOfFile(map_, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Proof)));
        return view_ != nullptr;
    }
    Proof* get() const { return view_; }

private:
    HANDLE map_ = nullptr;
    Proof* view_ = nullptr;
};
