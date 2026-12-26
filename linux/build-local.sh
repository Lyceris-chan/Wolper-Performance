#!/usr/bin/env bash
# Build the local Windows x64 game module on Linux and package it with Tempest.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
root="$(pwd -P)"
if [[ -n ${LLVM_MINGW_BIN:-} ]]; then export PATH="$LLVM_MINGW_BIN:$PATH"; fi
command -v x86_64-w64-mingw32-clang++ >/dev/null || {
    echo "Point LLVM_MINGW_BIN at the bin folder of LLVM-MinGW (UCRT)." >&2
    exit 1
}
signing_key="${XDG_CONFIG_HOME:-$HOME/.config}/com.lowrezstudio.tempest/signing/tempest.key"
test -r "$signing_key"
cd source
build=out/build/proton
product=runtime/products/performance
version=$(awk '$1=="VERSION" {print $2}' "$product/CMakeLists.txt")
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+\+proton\.[0-9]+$ ]]
cmake -S . -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/source/llvm-mingw.cmake" \
    -DWOLPER_PRODUCT=performance -DWOLPER_SHIP_SYMBOLS=OFF -DWOLPER_OBFUSCATE=OFF \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
nice -n 12 cmake --build "$build" --parallel "${JOBS:-4}"
stage=$(mktemp -d "$root/out/package.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
mkdir -p "$stage/mod/dlls/64"
cp "$build/bin/WolperPerformance.dll" "$stage/mod/dlls/64/"
cp "$product"/package/WolperPerformance/{icon.png,README.md} "$stage/mod/"
sed "/^\[mod\]$/a version = \"$version\"" "$product/package/WolperPerformance/manifest.toml" >"$stage/mod/manifest.toml"
{
    printf '\n## License and credits\n'
    for license in "$product"/LICENSE runtime/ext/{Detours/LICENSE.md,fonts/selawik/LICENSE.txt,imgui/LICENSE.txt,json.hpp.LICENSE.MIT,kiero/LICENSE,kiero/minhook/LICENSE.txt,mimalloc/LICENSE}; do
        printf '\n### %s\n\n```text\n' "$license"
        cat "$license"
        printf '\n```\n'
    done
} >>"$stage/mod/README.md"
file="WOLPER-Performance-$version.tempest"
tempest mod pack "$stage/mod" "$stage/$file" --key "$signing_key"
tempest mod check "$stage/$file" --json
python3 "$root/verify_local.py" "$stage/$file" "$build/bin/WolperPerformance.dll"
if ! tempest mod verify "$stage/$file"; then
    echo "The local key verified above is not on Tempest's active public trust list." >&2
fi
mv -f -- "$stage/$file" "$root/out/$file"
cd "$root/out"
sha256sum "$file" | tee "$file.sha256"
