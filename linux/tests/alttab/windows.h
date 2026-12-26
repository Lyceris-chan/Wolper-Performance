#pragma once
#include "../mock/windows.h"
#include <cassert>
#include <cstdint>

using BOOL = int;
using UINT = unsigned int;
using LONG = long;
using LONG_PTR = std::intptr_t;
using HRESULT = std::int32_t;
using HWND = void*;
using HMONITOR = void*;

#define STDMETHODCALLTYPE
#define TRUE 1
#define FALSE 0
#define S_OK 0
#define E_FAIL static_cast<HRESULT>(0x80004005u)
#define SUCCEEDED(hr) ((hr) >= 0)
#define FAILED(hr) ((hr) < 0)

constexpr DWORD MONITOR_DEFAULTTONEAREST = 2;
constexpr int GWL_STYLE = -16;
constexpr LONG_PTR WS_OVERLAPPEDWINDOW = 0x00CF0000L;
constexpr LONG_PTR WS_POPUP = static_cast<LONG_PTR>(0x80000000u);
constexpr LONG_PTR WS_VISIBLE = 0x10000000L;
inline HWND const HWND_NOTOPMOST = reinterpret_cast<HWND>(static_cast<std::intptr_t>(-2));
constexpr UINT SWP_FRAMECHANGED = 0x0020;
constexpr UINT SWP_NOACTIVATE = 0x0010;
constexpr UINT SWP_NOOWNERZORDER = 0x0200;

struct RECT {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
};

struct MONITORINFO {
    DWORD cbSize = 0;
    RECT rcMonitor{};
    RECT rcWork{};
    DWORD dwFlags = 0;
};

struct MockWinState {
    RECT monitor{0, 0, 1920, 1080};
    LONG_PTR style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    HWND lastFitWindow = nullptr;
    HWND lastInsertAfter = nullptr;
    RECT lastFitRect{0, 0, 0, 0};
    UINT lastSwpFlags = 0;
    int fitCount = 0;
};

inline MockWinState g_win;

inline HMONITOR MonitorFromWindow(HWND hwnd, DWORD) {
    return hwnd ? reinterpret_cast<HMONITOR>(1) : nullptr;
}

inline BOOL GetMonitorInfoW(HMONITOR monitor, MONITORINFO* info) {
    if (!monitor || !info || info->cbSize != sizeof(MONITORINFO)) return FALSE;
    info->rcMonitor = g_win.monitor;
    info->rcWork = g_win.monitor;
    info->dwFlags = 1;
    return TRUE;
}

inline LONG_PTR GetWindowLongPtrW(HWND, int index) {
    assert(index == GWL_STYLE);
    return g_win.style;
}

inline LONG_PTR SetWindowLongPtrW(HWND, int index, LONG_PTR value) {
    assert(index == GWL_STYLE);
    const LONG_PTR prev = g_win.style;
    g_win.style = value;
    return prev;
}

inline BOOL SetWindowPos(HWND hwnd, HWND insertAfter, int x, int y, int cx, int cy, UINT flags) {
    g_win.lastFitWindow = hwnd;
    g_win.lastInsertAfter = insertAfter;
    g_win.lastFitRect = {x, y, x + cx, y + cy};
    g_win.lastSwpFlags = flags;
    ++g_win.fitCount;
    return TRUE;
}
