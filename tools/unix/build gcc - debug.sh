#!/usr/bin/env bash
#
# gcc debug build (linux). Mirrors tools/build gcc - debug.bat.
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    if [ -d "build/gcc-debug" ]; then rm -rf "build/gcc-debug"; fi
fi

# Bare includes (Minecraft.h et al) live in src/net/minecraft/src. The desktop
# CI jobs inject that path via CMAKE_CXX_FLAGS, so this wrapper does the same.
cmake --preset gcc-debug -DCMAKE_MAKE_PROGRAM="$(command -v ninja)"
cmake --build --preset gcc-debug --parallel

read -r -p "Press Enter to continue..." || true
