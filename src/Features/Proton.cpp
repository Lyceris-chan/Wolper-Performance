#include "Proton.h"

#include <charconv>
#include <string_view>
#include <windows.h>

#include "src/PerformanceState.h"

namespace {
    constinit Proton::Launch g_launch;

    template<std::size_t N>
    std::string_view ReadOption(const char* name, char (&storage)[N]) {
        const DWORD size = GetEnvironmentVariableA(name, storage, N);
        return size > 0 && size < N ? std::string_view(storage, size) : std::string_view{};
    }

    void ReadCpuPair(Proton::Launch& info) {
        // A Proton topology override can renumber the Linux CPUs from the launcher.
        char buffer[32]{};
        if (GetEnvironmentVariableA("WINE_CPU_TOPOLOGY", buffer, sizeof(buffer)) || GetEnvironmentVariableA("PROTON_CPU_TOPOLOGY", buffer, sizeof(buffer))) return;
        const auto pair = ReadOption("WOLPER_CPU_PAIR", buffer);
        if (pair.empty()) return;
        const char* end = pair.data() + pair.size();
        unsigned game = 0;
        unsigned render = 0;
        const auto first = std::from_chars(pair.data(), end, game);
        if (first.ec != std::errc{} || first.ptr == end || *first.ptr != ',') return;
        const auto second = std::from_chars(first.ptr + 1, end, render);
        if (second.ec != std::errc{} || second.ptr != end || game >= 64 || render >= 64 || game == render) return;
        info.gameCpu = static_cast<int>(game);
        info.renderCpu = static_cast<int>(render);
    }

    Proton::Launch Detect() {
        Proton::Launch info;
        const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        info.wine = ntdll && GetProcAddress(ntdll, "wine_get_version");
        if (!info.wine) return info;
        ReadCpuPair(info);

        // DXVK reads these before this DLL may be loaded. Report requests
        // from the launcher without claiming that the driver honoured them.
        char buffer[64]{};
        const auto cap = ReadOption("DXVK_FRAME_RATE", buffer);
        if (!cap.empty()) {
            unsigned fps = 0;
            const auto result = std::from_chars(cap.data(), cap.data() + cap.size(), fps);
            if (result.ec == std::errc{} && result.ptr == cap.data() + cap.size() && fps <= 1500) info.frameLimit = fps;
        }
        const auto mode = ReadOption("DXVK_FRAME_PACE", buffer);
        info.lowLatencyRequested = mode.starts_with("low-latency") || (mode.empty() && ReadOption("PROTON_DXVK_LOWLATENCY", buffer) == "1");
        return info;
    }
} // namespace

namespace Proton {
    const Launch& Settings() {
        return g_launch;
    }

    void Configure(const bool enabled) {
        static const Launch detected = Detect();
        g_launch = detected;
        g_launch.active = detected.wine && enabled;
    }

    void Adapt(PerformanceProduct::BoostSettings& boost, const PerformanceProduct::BoostProfile profile) {
        if (!Active()) return;
        using namespace PerformanceProduct;
        // Under Proton, Windows CPU sets are skipped, so each preset enables
        // the verified zero-notice optimizations that work under Wine/DXVK.
        if (profile == BoostProfile::Minimal) {
            boost.d3d11StateCache = true;
            boost.fasterGpuSync = true;
            boost.spinLocks = true;
            boost.renderHandOff = true;
            boost.gamePriority = GamePriority::AboveNormal;
            boost.holdProcessor = true;
        } else if (profile == BoostProfile::Recommended) {
            boost.ownHiddenBody = true;
            boost.skipDepthPrePass = true;
            boost.fastAllocator = true;
            boost.keepTexturesLoaded = true;
            boost.fewerMouseMessages = true;
        } else if (profile == BoostProfile::Maximum) {
            boost.keepTexturesLoaded = true;
            boost.fewerMouseMessages = true;
        }
        boost.dedicatedCore = false;
        boost.dedicatedRenderCore = false;
        boost.cacheCores = false;
        boost.clearReservedCores = false;
        boost.avoidInterruptCores = false;
        boost.fullSpeedInBackground = false;
        boost.gameScheduling = false;
        boost.fastEvents = FastEvents::Off;
        boost.flipPresentation = false;
        boost.lowLatency = false;
    }
} // namespace Proton
