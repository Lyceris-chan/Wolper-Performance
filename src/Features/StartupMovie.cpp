#include "StartupMovie.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <windows.h>

#include "src/Platform/DebugLog.h"
#include "src/Platform/ModuleScanner.h"

namespace {
    using StartupMovie::Status;

    // ATgClientHUD::PostBeginPlay checks a process-global played flag before
    // loading the Scaleform movie L"GAPeach.GAPeachStartupPC":
    //   +0x000: 83 3D <disp32> 00          cmp dword ptr [rip+disp], 0
    //   +0x007: 0F 85 31 01 00 00          jne +0x13E
    //   +0x00D: 48 8B 15 <disp32>          mov rdx, [rip+disp]
    //   +0x014: 48 85 D2 75 1F             test rdx, rdx ; jne +0x1F
    //   ...
    //   +0x0F7: 4C 8D 05 <disp32>          lea r8, [rip+disp] ; L"GAPeach.GAPeachStartupPC"
    //   ...
    //   +0x13E: C7 05 <disp32> 01 00 00 00 mov dword ptr [rip+disp], 1
    constexpr char kStartupMoviePattern[] =
        "83 3D ? ? ? ? 00 0F 85 31 01 00 00 48 8B 15 ? ? ? ? 48 85 D2 75 1F";
    constexpr std::size_t kCompareLength = 7;
    constexpr std::size_t kCompareDispOffset = 2;
    constexpr std::size_t kMovieNameOffset = 0xF7;
    constexpr std::size_t kMovieNameLength = 7;
    constexpr std::size_t kMovieNameDispOffset = 3;
    constexpr std::size_t kPlayedStoreOffset = 0x13E;
    constexpr std::size_t kPlayedStoreLength = 10;
    constexpr std::size_t kPlayedStoreDispOffset = 2;
    // UTF-16LE prefix of L"GAPeach.GAPeachStartupPC" (2 bytes per code unit
    // in Windows PE regardless of host wchar_t width).
    constexpr char16_t kMoviePrefix[] = u"GAPeach.";
    constexpr std::size_t kMoviePrefixBytes = sizeof(kMoviePrefix) - sizeof(char16_t);

    bool g_lookupAttempted = false;
    volatile LONG* g_gaPeachPlayed = nullptr;
    LONG g_previousValue = 0;
    bool g_applied = false;
    std::atomic<Status> g_status{Status::Off};

    bool MatchesLeaR8Rip(const BYTE* instruction) {
        return instruction[0] == 0x4C && instruction[1] == 0x8D && instruction[2] == 0x05;
    }

    bool MatchesMovDwordRipOne(const BYTE* instruction) {
        return instruction[0] == 0xC7 && instruction[1] == 0x05 &&
               instruction[6] == 0x01 && instruction[7] == 0x00 &&
               instruction[8] == 0x00 && instruction[9] == 0x00;
    }

    template<typename T>
    T RipTarget(const BYTE* instruction, const std::size_t length, const std::size_t dispOffset) {
        std::int32_t disp = 0;
        std::memcpy(&disp, instruction + dispOffset, sizeof(disp));
        return reinterpret_cast<T>(const_cast<BYTE*>(instruction + length + disp));
    }

    bool InBounds(const void* address, const std::size_t size, const BYTE* begin, const BYTE* end) {
        const auto ptr = reinterpret_cast<std::uintptr_t>(address);
        const auto lo = reinterpret_cast<std::uintptr_t>(begin);
        const auto hi = reinterpret_cast<std::uintptr_t>(end);
        return ptr >= lo && ptr <= hi && size <= hi - ptr;
    }

    bool ModuleInfo(const BYTE*& begin, const BYTE*& end, const IMAGE_NT_HEADERS*& ntOut) {
        const BYTE* const base = ModuleScanner::GetModuleBase(L"Paladins.exe");
        if (!base) return false;
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
        if (dos->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) || dos->e_lfanew > 0x10000) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.SizeOfImage <= 0x1000) return false;
        begin = base;
        end = base + nt->OptionalHeader.SizeOfImage;
        ntOut = nt;
        return true;
    }

    bool IsWritableInSection(const BYTE* base, const BYTE* end, const IMAGE_NT_HEADERS* nt, const void* address, const std::size_t size) {
        const auto ptr = reinterpret_cast<std::uintptr_t>(address);
        const auto baseAddr = reinterpret_cast<std::uintptr_t>(base);
        if (ptr < baseAddr) return false;
        const std::size_t rva = static_cast<std::size_t>(ptr - baseAddr);
        const std::size_t sectionCount = nt->FileHeader.NumberOfSections;
        const auto* sections = reinterpret_cast<const IMAGE_SECTION_HEADER*>(
            reinterpret_cast<const BYTE*>(&nt->OptionalHeader) + nt->FileHeader.SizeOfOptionalHeader);
        if (sectionCount == 0 || !InBounds(sections, sectionCount * sizeof(IMAGE_SECTION_HEADER), base, end)) {
            return false;
        }
        for (std::size_t i = 0; i < sectionCount; ++i) {
            const std::size_t secSize = sections[i].Misc.VirtualSize ? sections[i].Misc.VirtualSize : sections[i].SizeOfRawData;
            if (rva >= sections[i].VirtualAddress && secSize >= size && rva - sections[i].VirtualAddress <= secSize - size) {
                return (sections[i].Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
            }
        }
        return false;
    }

    volatile LONG* ResolvePlayedFlag() {
        g_lookupAttempted = true;
        const BYTE* imageBegin = nullptr;
        const BYTE* imageEnd = nullptr;
        const IMAGE_NT_HEADERS* nt = nullptr;
        if (!ModuleInfo(imageBegin, imageEnd, nt)) return nullptr;

        const BYTE* const site = ModuleScanner::FindPattern(kStartupMoviePattern, L"Paladins.exe");
        if (!site) return nullptr;
        if (!InBounds(site, kPlayedStoreOffset + kPlayedStoreLength, imageBegin, imageEnd)) return nullptr;

        const BYTE* const movieLea = site + kMovieNameOffset;
        const BYTE* const playedStore = site + kPlayedStoreOffset;
        if (!MatchesLeaR8Rip(movieLea) || !MatchesMovDwordRipOne(playedStore)) return nullptr;

        auto* const flagFromCompare = RipTarget<volatile LONG*>(site, kCompareLength, kCompareDispOffset);
        auto* const flagFromStore = RipTarget<volatile LONG*>(playedStore, kPlayedStoreLength, kPlayedStoreDispOffset);
        if (!flagFromCompare || flagFromCompare != flagFromStore) return nullptr;
        if ((reinterpret_cast<std::uintptr_t>(flagFromCompare) & 3u) != 0) return nullptr;
        const void* const flagPtr = const_cast<const LONG*>(flagFromCompare);
        if (!InBounds(flagPtr, sizeof(LONG), imageBegin, imageEnd)) return nullptr;
        if (!IsWritableInSection(imageBegin, imageEnd, nt, flagPtr, sizeof(LONG))) return nullptr;

        const auto* const movieName = RipTarget<const BYTE*>(movieLea, kMovieNameLength, kMovieNameDispOffset);
        if (!movieName || !InBounds(movieName, kMoviePrefixBytes, imageBegin, imageEnd)) return nullptr;
        if (std::memcmp(movieName, kMoviePrefix, kMoviePrefixBytes) != 0) return nullptr;

        return flagFromCompare;
    }
} // namespace

namespace StartupMovie {
    void Apply(const bool enabled) {
        if (!enabled) {
            if (g_applied && g_gaPeachPlayed) {
                InterlockedCompareExchange(g_gaPeachPlayed, g_previousValue, 1);
                g_applied = false;
                DebugLog::Print("startup movie: restored played flag to %ld", static_cast<long>(g_previousValue));
            }
            g_status.store(Status::Off, std::memory_order_relaxed);
            return;
        }

        if (!g_lookupAttempted) {
            g_gaPeachPlayed = ResolvePlayedFlag();
        }
        if (!g_gaPeachPlayed) {
            g_status.store(Status::Unsupported, std::memory_order_relaxed);
            DebugLog::Print("startup movie: Georgia startup movie flag not found");
            return;
        }
        if (!g_applied) {
            g_previousValue = InterlockedExchange(g_gaPeachPlayed, 1);
            g_applied = true;
            DebugLog::Print("startup movie: Georgia startup movie skipped (previous=%ld)", static_cast<long>(g_previousValue));
        }
        g_status.store(Status::Active, std::memory_order_relaxed);
    }

    Status CurrentStatus() {
        return g_status.load(std::memory_order_relaxed);
    }
} // namespace StartupMovie
