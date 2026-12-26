#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"/../..
base=runtime/products/performance
clang++ -O2 -std=c++20 -Wall -Wextra -Werror -Iout/tests/alttab -I"$base" -Iruntime out/tests/alttab/test.cpp "$base"/src/Features/{Proton,InstantAltTab}.cpp -o out/tests/alttab/test
exe=out/tests/alttab/test
unset WINE_HOST NO_NTDLL
"$exe"
WINE_HOST=1 "$exe"
