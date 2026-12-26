#pragma once
namespace DebugLog {
    template<typename... Args>
    inline void Print(const char*, Args&&...) {}
} // namespace DebugLog
