#!/usr/bin/env bash
# Builds everything of the PS5 title that is not the game: the runtime, its Vulkan renderer, RADV and the title's host.
# Ubuntu 24.04 with: clang-18 lld-18 llvm-18-dev cmake ninja-build rsync wget unzip bison flex glslang-tools spirv-tools pkg-config
#   libelf-dev zlib1g-dev python3-mako python3-ply python3-yaml mingw-w64 libz-mingw-w64-dev, and "pip install 'meson>=1.4,<1.9'".
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
deps=${CK_DEPS:-$root/.deps}; S=$deps/simpsons-builder; build=$root/build; third=$build/_deps; mkdir -p "$deps" "$third"
get() {  # folder, address, revision
  [ -d "$1" ] || { git init -q "$1"; git -C "$1" remote add origin "$2"; GIT_LFS_SKIP_SMUDGE=1 git -C "$1" fetch -q --depth 1 origin "$3"; git -C "$1" checkout -q FETCH_HEAD; git -C "$1" submodule update -q --init --depth 1; }
}
get "$S" https://github.com/LoZazaMastro/TheSimpsonsGame-PS5-Builder.git 59e7086b
get "$third/zydis-src" https://github.com/zyantific/zydis.git refs/tags/v4.1.1
get "$third/tomlplusplus-src" https://github.com/marzer/tomlplusplus.git refs/tags/v3.4.0
get "$third/imgui-src" https://github.com/ocornut/imgui.git refs/tags/v1.93.0
get "$third/sdl3-src" https://github.com/libsdl-org/SDL.git refs/tags/release-3.4.18
get "$third/vulkan_headers-src" https://github.com/KhronosGroup/Vulkan-Headers.git refs/tags/v1.3.296
get "$third/volk-src" https://github.com/zeux/volk.git refs/tags/vulkan-sdk-1.3.296.0
get "$third/vma-src" https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git refs/tags/v3.1.0
get "$third/glslang-src" https://github.com/KhronosGroup/glslang.git refs/tags/15.0.0
[ -f "$third/roboto/Roboto-Regular.ttf" ] || { wget -qO "$third/roboto.zip" https://github.com/googlefonts/roboto-2/releases/download/v2.138/roboto-unhinted.zip; unzip -qoj "$third/roboto.zip" '*Roboto-Regular.ttf' -d "$third/roboto"; }
[ -d "$deps/llvm-mingw-20240619-ucrt-x86_64" ] || {
  wget -qO "$deps/llvm-mingw.zip" https://github.com/mstorsjo/llvm-mingw/releases/download/20240619/llvm-mingw-20240619-ucrt-x86_64.zip
  unzip -q "$deps/llvm-mingw.zip" -d "$deps"; rm "$deps/llvm-mingw.zip"
}
[ -f "$S/.deps/prospero/environment.sh" ] || bash "$S/prospero/bootstrap.sh"  # the PS5 SDK and the Vulkan driver, pinned there
. "$S/.deps/prospero/environment.sh"
bash "$root/ps5/radv/build.sh" "$S/.deps/prospero" "$build/radv"  # the driver with submissions on a thread of their own
export RADV_ARCHIVE=$build/radv/libvulkan_radeon.ps5.a
python3 - "$third/roboto/Roboto-Regular.ttf" "$build/xbe_ui_font.cpp" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
open(sys.argv[2], 'w').write('#include <cstddef>\nnamespace app {\nextern const unsigned char kUiFont[] = {' + ','.join(map(str, data)) + '};\nextern const size_t kUiFontSize = sizeof(kUiFont);\n}\n')
PY
cmake -S "$root/ps5" -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/ps5/prospero/ps5-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DSRC="$root/engine" -DDEPS="$third" \
  -DCK_GENERATED="$root/ps5" -DUI_FONT="$build/xbe_ui_font.cpp" -DXBE_HASH="$root/ps5/Game_xbe.cpp"
cmake --build "$build"
# The builder links the game on the player's PC. A link without it here only makes the command files and the small objects that link needs.
bash "$root/ps5/prospero/link.sh" -Wl,--unresolved-symbols=ignore-all -Wl,--whole-archive "$build/libcknative.a" "$build/libckhost.a" -Wl,--no-whole-archive "$build/libckglsl.a" -o "$build/link"
echo "Now: scripts/build_kit.sh"
