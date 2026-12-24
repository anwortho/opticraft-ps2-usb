#!/usr/bin/env bash
#
# Desktop release build (linux). Mirrors tools/build msvc - release.bat.
# MSVC is Windows-only, so on linux this uses the native toolchain (gcc/clang
# via cmake's default generator) while keeping the same build directory and
# flags as the MSVC CI job.
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    if [ -d "build/msvc-release" ]; then rm -rf "build/msvc-release"; fi
fi

# Bare includes (Minecraft.h et al) live in src/net/minecraft/src; desktop
# needs this from the wrapper.
export CXXFLAGS="${CXXFLAGS:-} -I$PWD/src/net/minecraft/src"

cmake -S . -B build/msvc-release -G "Unix Makefiles" -A x64 -DMC_LOG_LEVEL=2
cmake --build build/msvc-release --parallel

echo
echo "Done: build/msvc-release (executable location depends on target)"
