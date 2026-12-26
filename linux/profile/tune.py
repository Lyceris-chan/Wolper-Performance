#!/usr/bin/env python3
"""Merge this profile with the user's current settings. Keep unrelated keys."""
import json
import re
import tomllib
from pathlib import Path


FEATURES = {
    "performanceProtonOptimizations": True,
    "performanceProtonPinThreads": False,
    "performanceBoostProfile": 4,
    "performanceSetupDone": True,
    "performanceEnabled": True,
    "performanceTargetFps": 237,
    "performanceMatchFrameRateLimit": 0.0,
    "performanceMenuFrameRateLimit": 0.0,
    "performanceBackgroundFrameRateLimit": 60.0,
    "performanceUpdateIntervalMs": 100,
    "performanceShowPointOnePercentLow": True,
    "performanceAnimationRate": 0,
    "performanceLightingRate": 0,
    "performanceHudRefresh": 0,
    "performanceHudAtScreenRate": True,
    "performanceReuseHudPicture": True,
    "performanceReuseUnchangedHud": True,
    "performanceOutOfSight": True,
    "performanceOwnHiddenBody": True,
    "performanceReuseBounds": True,
    "performanceSkipDepthPrePass": True,
    "performanceMemoryCleanup": 3,
    "performanceFasterCleanup": True,
    "performanceFasterDecals": True,
    "performanceFastAllocator": True,
    "performanceKeepTexturesLoaded": True,
    "performanceAvoidInterruptCores": False,
    "performanceDedicatedCore": False,
    "performanceDedicatedRenderCore": False,
    "performanceCacheCores": False,
    "performanceClearReservedCores": False,
    "performanceGamePriority": 1,
    "performanceGameScheduling": False,
    "performanceFullSpeedInBackground": False,
    "performanceHoldProcessor": True,
    "performanceBackgroundUsageChecks": True,
    "performanceFewerPopupChecks": True,
    "performanceFewerMouseMessages": True,
    "performanceFewerBackgroundUpdates": True,
    "performanceFewerHelperJobs": True,
    "performanceScriptCallCache": True,
    "performanceScriptVariables": True,
    "performanceFasterControllerPolling": True,
    "performanceFewerServerLookups": True,
    "performanceFasterGpuSync": True,
    "performanceD3d11StateCache": True,
    "performanceSpinLocks": True,
    "performanceRenderHandOff": True,
    "performanceFastEvents": 0,
    "performanceFlipPresentation": False,
    "performanceLowLatency": False,
}


def build(settings, unlocker):
    data = json.loads(settings)
    data["features"].update(FEATURES)
    tuned = (json.dumps(data, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode()
    existing = tomllib.loads(unlocker.decode())
    if existing.get("max_fps") not in (0, 237):
        raise ValueError("FPS Unlocker changed since the profile was prepared")
    uncapped = re.sub(rb"(?m)^(\s*max_fps\s*=\s*)[0-9]+", rb"\g<1>0", unlocker, count=1)
    if tomllib.loads(uncapped.decode()) != dict(existing, max_fps=0):
        raise ValueError("Unexpected FPS Unlocker config")
    return {
        "performance.json": tuned,
        "fps-unlocker.toml": uncapped,
        "tempest-launcher-lowlatency": Path(__file__).with_name("tempest-launcher-lowlatency").read_bytes(),
    }


if __name__ == "__main__":
    import sys
    output = Path(sys.argv[3])
    output.mkdir(parents=True, exist_ok=True)
    for name, content in build(Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes()).items():
        (output/name).write_bytes(content)
