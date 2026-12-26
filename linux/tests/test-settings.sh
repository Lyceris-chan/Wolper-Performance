#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"/../..
base=runtime/products/performance
clang++ -O2 -std=c++20 -Wall -Wextra -Werror -Iout/tests/mock -I"$base" -Iruntime out/tests/settings.cpp "$base"/src/{PerformanceSettings,PerformanceState,Features/Proton}.cpp -o out/tests/settings
testexe=out/tests/settings
unset WINE_HOST NO_NTDLL PROTON_DXVK_LOWLATENCY DXVK_FRAME_RATE DXVK_FRAME_PACE
DXVK_FRAME_RATE=237 PROTON_DXVK_LOWLATENCY=1 "$testexe" "$1" 0 1 0 0
WINE_HOST=1 NO_NTDLL=1 "$testexe" "$1" 0 1 0 0
export WINE_HOST=1
DXVK_FRAME_RATE=237 DXVK_FRAME_PACE=low-latency "$testexe" "$1" 1 1 237 1
DXVK_FRAME_RATE=237 DXVK_FRAME_PACE=low-latency-vrr "$testexe" "$1" 1 1 237 1
DXVK_FRAME_RATE=237 PROTON_DXVK_LOWLATENCY=1 "$testexe" "$1" 1 0 237 1
DXVK_FRAME_RATE=237x DXVK_FRAME_PACE=max-frame-latency PROTON_DXVK_LOWLATENCY=1 "$testexe" "$1" 1 1 0 0
DXVK_FRAME_RATE=999999999999999999999 "$testexe" "$1" 1 1 0 0
DXVK_FRAME_RATE=1501 "$testexe" "$1" 1 1 0 0
DXVK_FRAME_RATE=0 "$testexe" "$1" 1 1 0 0
DXVK_FRAME_RATE=144 PROTON_DXVK_LOWLATENCY=1 "$testexe" "$1" 1 1 144 1
"$testexe" "$1" 1 1 0 0
