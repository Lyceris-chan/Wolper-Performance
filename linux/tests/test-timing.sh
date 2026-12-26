#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"/../..
base=runtime/products/performance
clang++ -O2 -std=c++20 -Wall -Wextra -Werror -Iout/tests/timing -I"$base" -Iruntime out/tests/timing/test.cpp "$base"/src/Features/{Proton,FrameLimiter,DisplayRate}.cpp -o out/tests/timing/test
exe=out/tests/timing/test
unset WINE_HOST NO_TIMER
"$exe"
WINE_HOST=1 "$exe"
NO_TIMER=1 "$exe"
WINE_HOST=1 NO_TIMER=1 "$exe"
