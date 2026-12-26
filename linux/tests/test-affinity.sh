#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"/../..
base=runtime/products/performance
clang++ -O2 -std=c++20 -Wall -Wextra -Werror -pthread -Iout/tests/affinity -I"$base" -Iruntime out/tests/affinity/test.cpp "$base"/src/Features/{Proton,ProtonAffinity}.cpp -o out/tests/affinity/test
exe=out/tests/affinity/test
export WINE_HOST=1
unset WINE_CPU_TOPOLOGY PROTON_CPU_TOPOLOGY
for pair in '' '0' '-1,2' '0,0' '1,64' '0,2,' '0,02xx' '3,99999999999999999999999999999999999' '2,0,3'; do
    WOLPER_CPU_PAIR="$pair" "$exe" ignore
done
export WOLPER_CPU_PAIR=2,0
WINE_CPU_TOPOLOGY=8 "$exe" ignore
PROTON_CPU_TOPOLOGY=8 "$exe" ignore
WOLPER_CPU_PAIR=2,10 "$exe" siblings
"$exe" live
echo 'pass - invalid pairs, SMT siblings, topology overrides'
