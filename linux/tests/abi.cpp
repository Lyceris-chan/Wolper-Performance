#include "src/Runtime/ProductExtension.h"
#include "SDK.hpp"
#include <cstddef>
#include <type_traits>
using namespace SDK;
static_assert(ProductExtension::ApiVersion == 11);
static_assert(sizeof(ProductModuleApi) == 24);
static_assert(sizeof(ProductExtensionApi) == 136);
static_assert(sizeof(ProductFrameUpdate) == 40);
static_assert(sizeof(ProductPresentFrame) == 48);
static_assert(sizeof(ProductGraphicsDevice) == 16);
static_assert(sizeof(ProductHostApi) == 32);
static_assert(offsetof(ProductPresentFrame,graphics)==8);
static_assert(offsetof(ProductFrameUpdate,foreground)==33);
static_assert(offsetof(ProductExtensionApi,onPresent)==64);
static_assert(offsetof(ProductExtensionApi,renderOverlay)==104);
static_assert(offsetof(ProductExtensionApi,onRenderFrame)==128);
static_assert(std::is_standard_layout_v<ProductExtensionApi>);
static_assert(sizeof(UObject) == 0x60);
static_assert(sizeof(AActor) == 0x280);
static_assert(sizeof(APlayerController) == 0x76c);
static_assert(sizeof(AWorldInfo) == 0x9c8);
static_assert(sizeof(APawn) == 0x5a8);
static_assert(sizeof(UEngine) == 0x8a4);
static_assert(sizeof(ATgRepInfo_Game) == 0x620);
static_assert(sizeof(ATgRepInfo_Player) == 0x1714);
static_assert(offsetof(AWorldInfo,GRI)==0x548);
static_assert(offsetof(UEngine,TimeBetweenPurgingPendingKillObjects)==0x6c0);
static_assert(offsetof(APawn,Health)==0x3c4);
static_assert(offsetof(APlayerController,Pawn)==0x288);
static_assert(offsetof(ATgRepInfo_Game,r_GameType)==0x308);
static_assert(offsetof(ATgRepInfo_Game,r_eGameTimerState)==0x30c);
