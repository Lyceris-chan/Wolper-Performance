#include "windows.h"
#include "dxgi.h"
#include "src/Hooks/DetourTransaction.h"
#include "src/Runtime/ProductExtension.h"
#include "src/Features/InstantAltTab.h"
#include "src/Features/Proton.h"

#include <cassert>
#include <iostream>

namespace {
    using CreateSwapChainFn = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
    using SetFullscreenStateFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, BOOL, IDXGIOutput*);
    using ResizeTargetFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, const DXGI_MODE_DESC*);

    int g_createCalls = 0;
    bool g_failWindowedCreate = false;
    DXGI_SWAP_CHAIN_DESC g_lastCreateDesc{};
    int g_setFullscreenCalls = 0;
    BOOL g_lastFullscreenArg = FALSE;
    int g_resizeTargetCalls = 0;
    DXGI_MODE_DESC g_lastResizeMode{};

    IDXGISwapChain g_chain{};

    HRESULT STDMETHODCALLTYPE RealCreateSwapChain(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** out) {
        ++g_createCalls;
        g_lastCreateDesc = *desc;
        if (g_failWindowedCreate && desc->Windowed) return E_FAIL;
        g_chain.desc = *desc;
        *out = &g_chain;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE RealSetFullscreenState(IDXGISwapChain*, BOOL fullscreen, IDXGIOutput*) {
        ++g_setFullscreenCalls;
        g_lastFullscreenArg = fullscreen;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE RealResizeTarget(IDXGISwapChain*, const DXGI_MODE_DESC* mode) {
        ++g_resizeTargetCalls;
        if (mode) g_lastResizeMode = *mode;
        return S_OK;
    }

    template<typename Fn>
    Fn FindDetour(Fn original) {
        for (const auto& entry : g_detours) {
            if (entry.original == reinterpret_cast<void*>(original)) {
                return reinterpret_cast<Fn>(entry.detour);
            }
        }
        return nullptr;
    }
} // namespace

int main() {
    Proton::Configure(true);
    const bool wine = Proton::Active();

    void* factoryVtable[16]{};
    factoryVtable[10] = reinterpret_cast<void*>(RealCreateSwapChain);
    IDXGIFactory1 factory{{factoryVtable}};
    g_mockFactory = &factory;

    void* chainVtable[16]{};
    chainVtable[10] = reinterpret_cast<void*>(RealSetFullscreenState);
    chainVtable[14] = reinterpret_cast<void*>(RealResizeTarget);
    g_chain.vtable = chainVtable;

    // 1. Prepare attaches CreateSwapChain hook once (idempotent).
    InstantAltTab::Prepare();
    InstantAltTab::Prepare();
    auto hookedCreate = FindDetour(RealCreateSwapChain);
    assert(hookedCreate != nullptr);
    assert(g_detours.size() == 1);

    HWND gameWindow = reinterpret_cast<HWND>(0x1234);
    IDXGISwapChain* outChain = nullptr;

    // 2. Cold-start Fullscreen=True (native 1920x1080 FLIP_DISCARD) -> rewritten to Windowed=TRUE.
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferDesc = {1920, 1080};
    desc.BufferCount = 3;
    desc.OutputWindow = gameWindow;
    desc.Windowed = FALSE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    assert(SUCCEEDED(hookedCreate(&factory, nullptr, &desc, &outChain)));
    assert(g_createCalls == 1);
    assert(g_lastCreateDesc.Windowed == TRUE);
    assert(desc.Windowed == FALSE); // Caller's struct untouched.
    assert(g_win.fitCount == 0);

    // Update() on game thread fits borderless WS_POPUP, HWND_NOTOPMOST.
    InstantAltTab::Update();
    assert(g_win.fitCount == 1);
    assert(g_win.lastFitWindow == gameWindow);
    assert(g_win.lastInsertAfter == HWND_NOTOPMOST);
    assert((g_win.style & WS_OVERLAPPEDWINDOW) == 0);
    assert((g_win.style & WS_POPUP) != 0);
    assert(g_win.lastFitRect.left == 0 && g_win.lastFitRect.top == 0 && g_win.lastFitRect.right == 1920 && g_win.lastFitRect.bottom == 1080);

    // Calling Update() again with no pending change is a no-op.
    InstantAltTab::Update();
    assert(g_win.fitCount == 1);

    // 3. Blit (DISCARD) Fullscreen=True at native res: covered under Proton, exclusive on Windows.
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    g_win.style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    assert(SUCCEEDED(hookedCreate(&factory, nullptr, &desc, &outChain)));
    assert(g_lastCreateDesc.Windowed == (wine ? TRUE : FALSE));
    InstantAltTab::Update();
    assert(g_win.fitCount == (wine ? 2 : 1));

    // 4. Non-native resolution (1280x720) Fullscreen=True stays exclusive on both.
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.BufferDesc = {1280, 720};
    assert(SUCCEEDED(hookedCreate(&factory, nullptr, &desc, &outChain)));
    assert(g_lastCreateDesc.Windowed == FALSE);

    // 5. Single-buffer probe chain stays untouched.
    desc.BufferDesc = {1920, 1080};
    desc.BufferCount = 1;
    assert(SUCCEEDED(hookedCreate(&factory, nullptr, &desc, &outChain)));
    assert(g_lastCreateDesc.Windowed == FALSE);

    // 6. Failure fallback: if Windowed=TRUE CreateSwapChain fails, falls back to original desc.
    desc.BufferCount = 3;
    g_failWindowedCreate = true;
    const int callsBefore = g_createCalls;
    assert(SUCCEEDED(hookedCreate(&factory, nullptr, &desc, &outChain)));
    assert(g_createCalls == callsBefore + 2);
    assert(g_lastCreateDesc.Windowed == FALSE);
    g_failWindowedCreate = false;

    // 7. OnPresent attaches SetFullscreenState and ResizeTarget hooks.
    g_chain.desc.BufferDesc = {1920, 1080};
    g_chain.desc.OutputWindow = gameWindow;
    g_chain.desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ProductPresentFrame frame{&g_chain};
    InstantAltTab::OnPresent(frame);
    auto hookedSetFs = FindDetour(RealSetFullscreenState);
    auto hookedResize = FindDetour(RealResizeTarget);
    assert(hookedSetFs != nullptr && hookedResize != nullptr);

    // Mid-session switch to Fullscreen 1920x1080 is intercepted.
    DXGI_MODE_DESC nativeMode{1920, 1080};
    assert(hookedResize(&g_chain, &nativeMode) == S_OK);
    assert(g_resizeTargetCalls == 0);
    assert(hookedSetFs(&g_chain, TRUE, nullptr) == S_OK);
    assert(g_setFullscreenCalls == 0);
    const int fitsBefore = g_win.fitCount;
    InstantAltTab::Update();
    assert(g_win.fitCount == fitsBefore + 1);

    // Switching to non-native 1280x720 enters real fullscreen then resizes target.
    DXGI_MODE_DESC nonNative{1280, 720};
    assert(hookedResize(&g_chain, &nonNative) == S_OK);
    assert(g_setFullscreenCalls == 1 && g_lastFullscreenArg == TRUE);
    assert(g_resizeTargetCalls == 1 && g_lastResizeMode.Width == 1280);

    // Exiting / switching to windowed forwards SetFullscreenState(FALSE).
    assert(hookedSetFs(&g_chain, FALSE, nullptr) == S_OK);
    assert(g_setFullscreenCalls == 2 && g_lastFullscreenArg == FALSE);

    std::cout << "pass - instant alt-tab wine=" << wine << " create+present+resize+fallback\n";
}
