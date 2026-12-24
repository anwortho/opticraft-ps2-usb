#!/usr/bin/env bash
#
# PS2 build with stats but no VU1 terrain (linux). Mirrors
# tools/build ps2 stats vu0 terrain.bat.
#
set -e
cd "$(dirname "$0")/.."

# PS2 build changes often add/remove generated objects and compatibility shims.
# Default to incremental builds so small PS2 iteration changes do not rebuild
# the whole project. Use:
#   build ps2 stats vu0 terrain.sh clean
# only when CMake/source-list/toolchain changes leave stale objects behind.
if [ "${1,,}" = "clean" ]; then
    if [ -d "build/ps2-release" ]; then rm -rf "build/ps2-release"; fi
fi

CMAKE_EXE=cmake
if ! command -v "$CMAKE_EXE" >/dev/null 2>&1; then
    echo "ERROR: CMake was not found on PATH."
    exit 1
fi

"$CMAKE_EXE" --preset ps2-release -DPS2_ENABLE_SOUND=ON -DPS2_ENABLE_PERSPECTIVE_TEXTURES=ON -DPS2_RENDER_STATS=ON -DPS2_ENABLE_VU1_TERRAIN=OFF -DMC_LOG_LEVEL=3
"$CMAKE_EXE" --build --preset ps2-release --parallel
read -r -p "Press Enter to continue..." || true
