#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <unordered_map>

using BOOL = int;
using BOOLEAN = unsigned char;
using DWORD = std::uint32_t;
using ULONG = unsigned long;
using PULONG = ULONG*;
using LONG = long;
using LONGLONG = long long;
using HANDLE = void*;
using HMODULE = void*;
using LPCWSTR = const wchar_t*;
using LPDWORD = DWORD*;
using DWORD_PTR = std::uintptr_t;

#define WINAPI
#define NTAPI
#define TRUE 1
#define FALSE 0

#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_ERROR_RETURN 0x7fffffff
#define THREAD_SET_INFORMATION 0x0020
#define THREAD_QUERY_INFORMATION 0x0040
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
#define PROCESS_POWER_THROTTLING_EXECUTION_SPEED 0x1

struct LARGE_INTEGER {
    LONGLONG QuadPart;
};

struct PROCESS_POWER_THROTTLING_STATE {
    ULONG Version;
    ULONG ControlMask;
    ULONG StateMask;
};

enum PROCESS_INFORMATION_CLASS {
    ProcessPowerThrottling = 4,
};

inline int g_mockImage;
inline unsigned g_qpcCalls = 0;
inline unsigned g_setProcessInfoCalls = 0;
inline unsigned g_loadLibraryCalls = 0;
inline DWORD g_currentThreadId = 1001;
inline std::unordered_map<DWORD, int> g_threadPriorities;
inline unsigned g_setPriorityCalls = 0;

inline HMODULE GetModuleHandleW(const wchar_t*) { return &g_mockImage; }
inline HMODULE LoadLibraryW(const wchar_t*) {
    ++g_loadLibraryCalls;
    return nullptr;
}
inline void* GetProcAddress(HMODULE module, const char* name) {
    if (module && !std::strcmp(name, "wine_get_version") && std::getenv("WINE_HOST")) return &g_mockImage;
    return nullptr;
}
inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* out) {
    out->QuadPart = 10'000'000LL;
    return TRUE;
}
inline BOOL QueryPerformanceCounter(LARGE_INTEGER* out) {
    ++g_qpcCalls;
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    out->QuadPart = static_cast<LONGLONG>(ts.tv_sec) * 10'000'000LL + static_cast<LONGLONG>(ts.tv_nsec) / 100LL;
    return TRUE;
}
inline DWORD GetCurrentThreadId() { return g_currentThreadId; }
inline HANDLE GetCurrentThread() { return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(g_currentThreadId)); }
inline HANDLE GetCurrentProcess() { return reinterpret_cast<HANDLE>(1); }
inline HANDLE OpenThread(DWORD, BOOL, DWORD tid) { return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(tid)); }
inline BOOL CloseHandle(HANDLE) { return TRUE; }
inline int GetThreadPriority(HANDLE h) {
    const DWORD tid = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(h));
    auto it = g_threadPriorities.find(tid);
    return it == g_threadPriorities.end() ? THREAD_PRIORITY_NORMAL : it->second;
}
inline BOOL SetThreadPriority(HANDLE h, int priority) {
    const DWORD tid = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(h));
    g_threadPriorities[tid] = priority;
    ++g_setPriorityCalls;
    return TRUE;
}
inline BOOL SetProcessInformation(HANDLE, PROCESS_INFORMATION_CLASS, void*, DWORD) {
    ++g_setProcessInfoCalls;
    return TRUE;
}
