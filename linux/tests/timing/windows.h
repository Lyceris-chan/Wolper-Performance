#pragma once
#include "../mock/windows.h"
#include <cassert>
using ULONGLONG=std::uint64_t;
using HANDLE=void*;
using HMONITOR=void*;
struct MONITORINFOEXW {unsigned cbSize;wchar_t szDevice[80];};
struct DEVMODEW {unsigned dmSize;unsigned dmDisplayFrequency;};
struct LARGE_INTEGER {std::int64_t QuadPart;};
constexpr DWORD MONITOR_DEFAULTTOPRIMARY=1,ENUM_CURRENT_SETTINGS=0,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION=2,TIMER_ALL_ACCESS=3,INFINITE=0xffffffff;
inline unsigned displays=0, hz=0, spins=0, waits=0, probes=0, sleeps=0;
inline std::int64_t now=1000000, waitFor=0;
inline ULONGLONG GetTickCount64(){return now/10000;}
inline HMONITOR MonitorFromWindow(void*,DWORD){return nullptr;}
inline bool GetMonitorInfoW(HMONITOR,MONITORINFOEXW*){return false;}
inline bool EnumDisplaySettingsW(const wchar_t*,DWORD,DEVMODEW* mode){++displays;mode->dmDisplayFrequency=hz;return hz!=0;}
inline void QueryPerformanceCounter(LARGE_INTEGER* out){out->QuadPart=now;}
inline void QueryPerformanceFrequency(LARGE_INTEGER* out){out->QuadPart=10000000;}
inline void CloseHandle(HANDLE){}
inline HANDLE CreateWaitableTimerExW(void*,void*,DWORD,DWORD){return std::getenv("NO_TIMER") ? nullptr : &image;}
inline bool SetWaitableTimerEx(HANDLE,LARGE_INTEGER* due,int,void*,void*,void*,int){assert(due->QuadPart<=0);waitFor=-due->QuadPart;return true;}
inline void WaitForSingleObject(HANDLE,DWORD){++waits;now+=waitFor;}
inline void Sleep(DWORD ms){++sleeps;now+=ms?ms*10000:100;}
inline void YieldProcessor(){++spins;now+=10;}
