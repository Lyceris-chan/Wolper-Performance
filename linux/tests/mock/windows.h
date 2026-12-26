#pragma once
#include <cstdlib>
#include <cstring>
#include <cstdint>
using HMODULE = void*;
using DWORD = std::uint32_t;
inline int image;
inline HMODULE GetModuleHandleW(const wchar_t*) { return std::getenv("NO_NTDLL") ? nullptr : &image; }
inline void* GetProcAddress(HMODULE module, const char* name) {
    return module && !std::strcmp(name, "wine_get_version") && std::getenv("WINE_HOST") ? &image : nullptr;
}
inline DWORD GetEnvironmentVariableA(const char* key, char* output, DWORD size) {
    const char* value = std::getenv(key);
    if (!value) return 0;
    const auto len = std::strlen(value);
    if (len >= size) return len + 1;
    std::memcpy(output, value, len + 1);
    return len;
}
