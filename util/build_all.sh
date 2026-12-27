#!/usr/bin/env bash
# Builds every ANetCHESS target from a Linux machine:
#   build-static  Linux x86-64, fully static
#   build-pi      Raspberry Pi / ARM64 Linux, fully static
#   build-win     Windows 64-bit
#   build-win32   Windows 32-bit
# Needs: cmake, gcc, aarch64-linux-gnu-gcc, x86_64-w64-mingw32-gcc, i686-w64-mingw32-gcc.
# A target whose compiler is missing is skipped.
set -euo pipefail
cd "$(dirname "$0")/.."

build() {
    local dir="$1" cc="$2"; shift 2
    if ! command -v "$cc" >/dev/null 2>&1; then echo "skip $dir ($cc not installed)"; return; fi
    cmake -S . -B "$dir" -DCMAKE_BUILD_TYPE=Release "$@" >/dev/null
    cmake --build "$dir" -j"${JOBS:-2}" >/dev/null
    echo "built $dir"
}

build build-static gcc                    -DCMAKE_EXE_LINKER_FLAGS=-static
build build-pi     aarch64-linux-gnu-gcc  -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-toolchain.cmake -DCMAKE_EXE_LINKER_FLAGS=-static
build build-win    x86_64-w64-mingw32-gcc -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-toolchain.cmake
build build-win32  i686-w64-mingw32-gcc   -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686-toolchain.cmake
