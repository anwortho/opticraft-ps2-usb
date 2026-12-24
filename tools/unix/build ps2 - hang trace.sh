#!/usr/bin/env bash
#
# Diagnostic build for a console that FREEZES rather than crashes (linux).
# Mirrors tools/build ps2 - hang trace.bat.
#
# Differences from "build ps2.sh":
#   MC_LOG_LEVEL=3      turns on MC_LOG_TRACE, which emits the per-frame
#                       breadcrumbs in Display_ps2.cpp (gs queue exec ->
#                       present -> presented). The last one written names the
#                       call the console stopped inside.
#   PS2_RENDER_STATS=ON adds the draw/depth/VU1 counter dumps to the periodic
#                       FRAME line.
#
# Log writes are synced per line on PS2 (MC_LOG_SYNC_WRITES in Log.h), so the
# tail of data/debug.log survives a hang instead of dying in the FILE buffer.
# That means one filesystem sync per line: EXPECT THIS BUILD TO BE SLOW. It is
# for reading debug.log after a freeze, not for playing.
#
# Sound stays OFF to match the build being debugged.
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    if [ -d "build/ps2-release" ]; then rm -rf "build/ps2-release"; fi
fi

CMAKE_EXE=cmake
if ! command -v "$CMAKE_EXE" >/dev/null 2>&1; then
    echo "ERROR: CMake was not found on PATH."
    exit 1
fi

"$CMAKE_EXE" --preset ps2-release -DPS2_ENABLE_SOUND=ON -DPS2_ENABLE_PERSPECTIVE_TEXTURES=ON -DPS2_RENDER_STATS=ON -DPS2_ENABLE_VU1_TERRAIN=ON -DMC_LOG_LEVEL=3
"$CMAKE_EXE" --build --preset ps2-release --parallel 10
read -r -p "Press Enter to continue..." || true
