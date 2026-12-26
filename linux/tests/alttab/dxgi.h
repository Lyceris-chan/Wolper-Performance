#pragma once
#include "windows.h"

struct IUnknown {};
struct IDXGIOutput {};

enum DXGI_SWAP_EFFECT {
    DXGI_SWAP_EFFECT_DISCARD = 0,
    DXGI_SWAP_EFFECT_SEQUENTIAL = 1,
    DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL = 3,
    DXGI_SWAP_EFFECT_FLIP_DISCARD = 4,
};

struct DXGI_MODE_DESC {
    UINT Width = 0;
    UINT Height = 0;
};

struct DXGI_SWAP_CHAIN_DESC {
    DXGI_MODE_DESC BufferDesc{};
    UINT BufferCount = 0;
    HWND OutputWindow = nullptr;
    BOOL Windowed = FALSE;
    DXGI_SWAP_EFFECT SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    UINT Flags = 0;
};

struct IDXGISwapChain;
struct IDXGIFactory {
    void** vtable;
};
struct IDXGIFactory1 : IDXGIFactory {};

struct IDXGISwapChain {
    void** vtable;
    DXGI_SWAP_CHAIN_DESC desc{};
    HRESULT GetDesc(DXGI_SWAP_CHAIN_DESC* out) const {
        *out = desc;
        return S_OK;
    }
};

#define IID_PPV_ARGS(ptr) (ptr)

inline IDXGIFactory1* g_mockFactory = nullptr;

inline HRESULT CreateDXGIFactory1(IDXGIFactory1** out) {
    *out = g_mockFactory;
    return g_mockFactory ? S_OK : E_FAIL;
}
