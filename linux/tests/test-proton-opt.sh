#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"/../..
base=runtime/products/performance
clang++ -O2 -std=c++20 -Wall -Wextra -Werror -pthread \
    -Iout/tests/proton_opt -I"$base" -Iruntime \
    out/tests/proton_opt/test.cpp \
    runtime/src/Platform/FastClock.cpp \
    "$base"/src/Features/WindowsScheduling.cpp \
    -o out/tests/proton_opt/test
exe=out/tests/proton_opt/test
unset WINE_HOST
"$exe"
WINE_HOST=1 "$exe"
