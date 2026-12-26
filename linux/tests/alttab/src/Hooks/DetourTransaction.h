#pragma once
#include <utility>
#include <vector>

struct MockDetourEntry {
    void* original;
    void* detour;
};

inline std::vector<MockDetourEntry> g_detours;

class DetourTransaction {
public:
    explicit DetourTransaction(const char*) {}
    template<typename T>
    void Attach(T* target, T detour) {
        pending_.push_back({reinterpret_cast<void*>(*target), reinterpret_cast<void*>(detour)});
    }
    bool Commit() {
        for (const auto& e : pending_) g_detours.push_back(e);
        return true;
    }
private:
    std::vector<MockDetourEntry> pending_;
};
