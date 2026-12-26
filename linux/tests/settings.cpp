#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include "src/PerformanceState.h"
#include "src/Features/Proton.h"
#include "src/Settings/Settings.h"
namespace PerformanceProduct { void RegisterSettings(); }
Settings::ProductProvider actions;
namespace Settings { void RegisterProduct(ProductProvider p) { actions = p; } }
static int requests;
static int altTabPrepares;
static int altTabBeforeFlip;
static bool flip;
namespace FlipPresentation { void Request(bool value) {++requests;flip=value;} }
namespace InstantAltTab { void Prepare() {++altTabPrepares; if (requests == 0) ++altTabBeforeFlip;} }
using namespace PerformanceProduct;
using Json = Settings::Json;
void verifyWine(const BoostSettings& b) {
    assert(!b.dedicatedCore && !b.dedicatedRenderCore && !b.cacheCores && !b.clearReservedCores && !b.avoidInterruptCores);
    assert(!b.fullSpeedInBackground && !b.gameScheduling);
    assert(!b.lowLatency && !b.flipPresentation && b.fastEvents == FastEvents::Off);
}
int main(int argc, char** argv) {
    assert(argc >= 5);
    bool wine = std::atoi(argv[2]), enabled = std::atoi(argv[3]), active = wine && enabled;
    const unsigned expectedCap = static_cast<unsigned>(std::atoi(argv[4]));
    RegisterSettings();
    actions.reset();
    assert(Proton::Active() == wine);
    assert(altTabPrepares == 1 && altTabBeforeFlip == 1);
    assert(requests == (wine ? 0 : 1));
    assert(Proton::Settings().wine == wine);
    if (wine) {
        verifyWine(state.boost);
        assert(state.boost.gamePriority == GamePriority::AboveNormal && state.boost.holdProcessor);
        assert(state.boost.ownHiddenBody && state.boost.skipDepthPrePass && state.boost.fastAllocator && state.boost.keepTexturesLoaded && state.boost.fewerMouseMessages);
        assert(!state.boost.stripVisualClutter && !state.boost.ambientMapEffects);
        assert(state.boost.animationRate == UpdateRate::EveryFrame && state.boost.lightingRate == UpdateRate::EveryFrame && state.boost.hudRefresh == UpdateRate::EveryFrame);
    }
    assert(state.menuFrameRateLimit == (wine ? 0 : 320));
    const int expectedResetTarget = (wine && expectedCap > 0) ? std::clamp(static_cast<int>(expectedCap), 30, 500) : 144;
    assert(state.targetFps == expectedResetTarget);
    Json original = Json::parse(std::ifstream(argv[1]));
    auto root = original;
    auto& f = root["features"];
    f["performanceProtonOptimizations"] = enabled;
    f["performanceFlipPresentation"] = true;
    f["performanceGamePriority"] = 1;
    f["performanceHoldProcessor"] = true;
    f["performanceFastEvents"] = 2;
    f["performanceLowLatency"] = true;
    f["performanceFastAllocator"] = true;
    f["performanceClearReservedCores"] = true;
    f["performanceDedicatedCore"] = true;
    f["performanceBoostProfile"] = 4;
    actions.load(root);
    assert(Proton::Active()==active && state.protonOptimizations==enabled);
    assert(Proton::Settings().frameLimit==expectedCap);
    if(argc>5) assert(Proton::Settings().lowLatencyRequested==(std::atoi(argv[5])!=0));
    if(active) {
        assert(requests==0);
        verifyWine(state.boost);
        assert(state.boost.fastAllocator && state.boost.holdProcessor && state.boost.gamePriority == GamePriority::AboveNormal);
        const auto minPreset = BoostPreset(BoostProfile::Minimal);
        assert(minPreset.d3d11StateCache && minPreset.fasterGpuSync && minPreset.spinLocks && minPreset.renderHandOff);
        assert(minPreset.gamePriority == GamePriority::AboveNormal && minPreset.holdProcessor);
        const auto recPreset = BoostPreset(BoostProfile::Recommended);
        assert(recPreset.spinLocks && recPreset.backgroundUsageChecks && recPreset.fasterControllerPolling && recPreset.scriptCallCache);
        assert(recPreset.ownHiddenBody && recPreset.skipDepthPrePass && recPreset.fastAllocator && recPreset.keepTexturesLoaded && recPreset.fewerMouseMessages);
        assert(recPreset.gamePriority == GamePriority::AboveNormal && recPreset.holdProcessor);
        assert(!recPreset.stripVisualClutter && !recPreset.ambientMapEffects);
        assert(recPreset.animationRate == UpdateRate::EveryFrame && recPreset.lightingRate == UpdateRate::EveryFrame && recPreset.hudRefresh == UpdateRate::EveryFrame);
        const auto maxPreset = BoostPreset(BoostProfile::Maximum);
        assert(maxPreset.fastAllocator && maxPreset.spinLocks && maxPreset.keepTexturesLoaded && maxPreset.fewerMouseMessages);
        assert(maxPreset.ambientMapEffects && maxPreset.stripVisualClutter && maxPreset.gamePriority == GamePriority::AboveNormal && maxPreset.holdProcessor);
        const auto offPreset = BoostPreset(BoostProfile::Off);
        assert(offPreset.gamePriority == GamePriority::Default && !offPreset.holdProcessor && !offPreset.d3d11StateCache);
    } else {
        assert(requests>0 && flip);
        assert(state.boost.holdProcessor && state.boost.fastAllocator && state.boost.flipPresentation && state.boost.lowLatency && state.boost.dedicatedCore);
        assert(BoostPreset(BoostProfile::Minimal).dedicatedCore);
        assert(BoostPreset(BoostProfile::Maximum).clearReservedCores);
    }
    assert(state.boost.d3d11StateCache && state.boost.fasterGpuSync && state.boost.reuseUnchangedHud && state.boost.reuseHudPicture);
    assert(state.targetFps==237 && state.menuFrameRateLimit==0 && state.matchFrameRateLimit==0 && state.backgroundFrameRateLimit==60);
    assert(state.setupDone);
    for(int id: {0,3,4,5,6}) {
        actions.reset();
        f["performanceBoostProfile"] = id;
        actions.load(root);
        assert(static_cast<int>(state.boostProfile)==id);
        if(active) verifyWine(state.boost);
        auto b=state.boost;
        Json saved = original;
        actions.save(saved,saved["features"],saved["keybinds"]);
        assert(saved["features"]["performanceProtonOptimizations"]==enabled && saved["keybinds"]==original["keybinds"]);
        actions.reset();actions.load(saved);assert(b==state.boost);
    }
    if(active) {
        assert(requests==0);
        actions.reset();actions.load(original);
        assert(Proton::Active());
        if (std::getenv("EXPECT_FINAL")) {
            Json saved=original;
            actions.save(saved,saved["features"],saved["keybinds"]);
            assert(state.boost.memoryCleanup==MemoryCleanup::Smart);
            assert(state.boost.gamePriority==GamePriority::AboveNormal && state.boost.holdProcessor);
            assert(state.boost.ownHiddenBody && state.boost.keepTexturesLoaded && state.boost.skipDepthPrePass);
            assert(state.showPointOnePercentLow && state.updateIntervalMs==100);
            if (saved != original) std::cerr<<Json::diff(original,saved).dump(2)<<'\n';
            assert(saved==original);
        }
    }
    std::cout << "ok  wine="<<wine<<"  opt="<<enabled<<"  DXVK="<<argv[4]<<"  all profiles and save/load\n";
}
