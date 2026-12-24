#!/usr/bin/env bash
#
# gcc release build with logging (linux). Mirrors tools/build gcc - release -debug.bat.
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    if [ -d "build/gcc-release" ]; then rm -rf "build/gcc-release"; fi
fi

# Bare includes (Minecraft.h et al) live in src/net/minecraft/src. The desktop
# CI jobs inject that path via CMAKE_CXX_FLAGS, so this wrapper does the same.
cmake --preset gcc-release -DMC_LOG_LEVEL=2 -DCMAKE_MAKE_PROGRAM="$(command -v ninja)"
cmake --build --preset gcc-release --parallel

read -r -p "Press Enter to continue..." || true
