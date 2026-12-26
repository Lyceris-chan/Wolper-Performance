#include "windows.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <chrono>

#include "src/Platform/FastClock.h"
#include "src/Features/DedicatedCore.h"
#include "src/Features/WindowsScheduling.h"

// Minimal DedicatedCore stub implementing only the thread-tracking methods
// tested with WindowsScheduling on Proton.
namespace DedicatedCore {
    static unsigned long g_game = 0;
    static unsigned long g_render = 0;
    unsigned long GameThread() { return g_game; }
    unsigned long RenderThread() { return g_render; }
    void NoteGameThread() { g_game = GetCurrentThreadId(); }
    void NoteRenderThread() {
        const DWORD tid = GetCurrentThreadId();
        if (tid != g_game) g_render = tid;
    }
} // namespace DedicatedCore

int main() {
    const bool wine = std::getenv("WINE_HOST") != nullptr;

    // 1. Test FastClock calibration, monotonicity, accuracy, and QPC bypass.
    FastClock::ResetForTests();
    g_qpcCalls = 0;
    const std::int64_t t0 = FastClock::Ticks();
    assert(g_qpcCalls >= 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(115));
    const std::int64_t t1 = FastClock::Ticks();
    assert(t1 > t0);
    const unsigned qpcAfterCalib = g_qpcCalls;

    std::int64_t prev = t1;
    for (int i = 0; i < 5000; ++i) {
        const std::int64_t cur = FastClock::Ticks();
        assert(cur >= prev);
        prev = cur;
    }
    if (wine) {
        // After calibration under Wine on invariant-TSC CPU, FastClock uses RDTSC directly.
        assert(FastClock::detail::g_state.ready.load());
        assert(g_qpcCalls == qpcAfterCalib);
        // Check rate accuracy against real CLOCK_MONOTONIC_RAW over 50 ms.
        LARGE_INTEGER refStart{}, refEnd{};
        QueryPerformanceCounter(&refStart);
        const std::int64_t fastStart = FastClock::Ticks();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        QueryPerformanceCounter(&refEnd);
        const std::int64_t fastEnd = FastClock::Ticks();
        const double refMs = static_cast<double>(refEnd.QuadPart - refStart.QuadPart) / 10000.0;
        const double fastMs = static_cast<double>(fastEnd - fastStart) / 10000.0;
        const double relErr = std::fabs(fastMs - refMs) / refMs;
        assert(relErr < 0.01); // Better than 1% even with scheduling jitter.
        // Check continuity: fastEnd is close to real QPC refEnd (within 2 ms).
        assert(std::llabs(fastEnd - refEnd.QuadPart) < 20'000LL);
    } else {
        // On native Windows, FastClock delegates to QPC directly.
        assert(!FastClock::detail::g_state.ready.load());
        assert(g_qpcCalls == qpcAfterCalib + 5000);
    }

    // 2. Test WindowsScheduling under Proton (priority only, no EcoQoS/MMCSS).
    g_setProcessInfoCalls = 0;
    g_loadLibraryCalls = 0;
    g_setPriorityCalls = 0;
    g_threadPriorities.clear();

    g_currentThreadId = 1001;
    DedicatedCore::NoteGameThread();
    // Single-threaded present must NOT register game thread as render thread.
    DedicatedCore::NoteRenderThread();
    assert(DedicatedCore::GameThread() == 1001 && DedicatedCore::RenderThread() == 0);

    WindowsScheduling::Update(PerformanceProduct::GamePriority::AboveNormal, false, false);
    assert(g_threadPriorities[1001] == THREAD_PRIORITY_ABOVE_NORMAL);
    assert(g_setProcessInfoCalls == 0 && g_loadLibraryCalls == 0);

    // Render thread presents for the first time.
    g_currentThreadId = 2002;
    DedicatedCore::NoteRenderThread();
    assert(DedicatedCore::RenderThread() == 2002);

    // Next frame on game thread elevates render thread too without touching EcoQoS/MMCSS.
    g_currentThreadId = 1001;
    WindowsScheduling::Update(PerformanceProduct::GamePriority::AboveNormal, false, false);
    assert(g_threadPriorities[1001] == THREAD_PRIORITY_ABOVE_NORMAL);
    assert(g_threadPriorities[2002] == THREAD_PRIORITY_ABOVE_NORMAL);
    assert(g_setProcessInfoCalls == 0 && g_loadLibraryCalls == 0);

    // Steady-state frame performs zero SetThreadPriority calls.
    const unsigned callsSteady = g_setPriorityCalls;
    WindowsScheduling::Update(PerformanceProduct::GamePriority::AboveNormal, false, false);
    assert(g_setPriorityCalls == callsSteady);

    // Switching back to Default restores both threads to NORMAL.
    WindowsScheduling::Update(PerformanceProduct::GamePriority::Default, false, false);
    assert(g_threadPriorities[1001] == THREAD_PRIORITY_NORMAL);
    assert(g_threadPriorities[2002] == THREAD_PRIORITY_NORMAL);

    std::cout << "pass - wine=" << wine << " fastClockReady=" << FastClock::detail::g_state.ready.load()
              << " priorityCalls=" << g_setPriorityCalls << "\n";
    return 0;
}
