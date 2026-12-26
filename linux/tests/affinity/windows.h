#pragma once
#include "../mock/windows.h"
#include <cassert>
#include <array>
#include <sched.h>
#include <unistd.h>
using DWORD_PTR=uint64_t;
using HANDLE=void*;
struct GROUP_AFFINITY {uint64_t Mask; unsigned short Group;};
struct SYSTEM_LOGICAL_PROCESSOR_INFORMATION {uint64_t ProcessorMask; int Relationship;};
constexpr int RelationProcessorCore=0, THREAD_QUERY_INFORMATION=1,THREAD_SET_INFORMATION=2,SYNCHRONIZE=4, FALSE=0,WAIT_OBJECT_0=0;
inline thread_local DWORD currentID = gettid();
inline bool rejectSecond=false, badOwner=false, oneGroup=true;
inline int writes=0, opened=0, closed=0, queries=0;
inline DWORD presenter=0;
inline uint64_t allowed=0xffff;
inline DWORD GetCurrentThreadId(){return currentID;}
inline DWORD GetCurrentProcessId(){return getpid();}
inline HANDLE GetCurrentProcess(){return reinterpret_cast<HANDLE>(uintptr_t(getpid()));}
inline HANDLE OpenThread(int rights,int inherit,DWORD id){assert(rights==7 && inherit==0); ++opened;return reinterpret_cast<HANDLE>(uintptr_t(id));}
inline int CloseHandle(HANDLE){++closed;return 1;}
inline int WaitForSingleObject(HANDLE,int ms){assert(!ms);return 258;}
inline DWORD GetProcessIdOfThread(HANDLE){return badOwner?getpid()+1:getpid();}
inline unsigned GetActiveProcessorGroupCount(){return oneGroup?1:2;}
inline int GetProcessAffinityMask(HANDLE,DWORD_PTR *current,DWORD_PTR *system){*system=0xffff;*current=allowed;return 1;}
inline int GetLogicalProcessorInformation(SYSTEM_LOGICAL_PROCESSOR_INFORMATION* data,DWORD* size) {
    auto required=8*sizeof(*data);if(!data){*size=required;return 0;}
    assert(*size==required);
    for(int i=0;i<8;i++) data[i]={uint64_t(0x101)<<i,RelationProcessorCore};
    return 1;
}
inline uint64_t getMask(pid_t id) {
    cpu_set_t s; CPU_ZERO(&s); assert(sched_getaffinity(id,sizeof(s),&s)==0);
    uint64_t mask=0; for(int i=0;i<64;i++) if(CPU_ISSET(i,&s)) mask|=1ull<<i;
    return mask;
}
inline int GetThreadGroupAffinity(HANDLE h, GROUP_AFFINITY* info){
    ++queries; info->Mask = getMask(uintptr_t(h));info->Group=0;return 1;
}
inline DWORD_PTR SetThreadAffinityMask(HANDLE h,DWORD_PTR mask){
    auto id=uintptr_t(h); assert(id==GetCurrentThreadId() || id==presenter);
    if(rejectSecond && id==presenter && mask!=0xffff) return 0;
    auto prev=getMask(id);
    cpu_set_t s; CPU_ZERO(&s);for(int i=0;i<64;i++) if((1ull<<i)&mask)CPU_SET(i,&s);
    ++writes;assert(sched_setaffinity(id,sizeof(s),&s)==0);return prev;
}
