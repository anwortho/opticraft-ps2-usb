#!/usr/bin/env bash
#
# PS2 debug build with network logging (linux). Mirrors tools/build ps2 - DEBUG NET.bat.
#
set -e
cd "$(dirname "$0")/.."

# PS2 build changes often add/remove generated objects and compatibility shims.
# Default to incremental builds so small PS2 iteration changes do not rebuild
# the whole project. Use:
#   build ps2 - DEBUG NET.sh clean
# only when CMake/source-list/toolchain changes leave stale objects behind.
if [ "${1,,}" = "clean" ]; then
    if [ -d "build/ps2-release" ]; then rm -rf "build/ps2-release"; fi
fi

CMAKE_EXE=cmake
if ! command -v "$CMAKE_EXE" >/dev/null 2>&1; then
    echo "ERROR: CMake was not found on PATH."
    exit 1
fi

# Staging is a plain directory copy, so it is done with cp rather than
# through the cmake `ps2-data` target: this works before any build at all,
# without a configured build directory. bin/ps2/usb is shaped like the root of
# the pendrive -- copy its contents to the drive.
#
# data/resources_ps2 is staged as data/resources because that is the name the
# asset keys use. newsound/ambient and sound/loops are dropped for SPU2 space;
# see the ps2-data target in cmake/ps2.cmake.
if [ "${1,,}" = "data" ]; then
    USBDATA="bin/ps2/usb/MCBETA/data"
    echo "Staging assets into $USBDATA ..."
    mkdir -p "$USBDATA"
    cp -r "data/assets" "$USBDATA/assets"
    cp -r "data/startup" "$USBDATA/startup"
    # Wiped rather than merged: cp would leave behind whatever a previous
    # staging put there, and a stale desktop data/resources tree mixed into
    # the converted ADPCM tree is files the PS2 mixer cannot play.
    rm -rf "$USBDATA/resources"
    cp -r "data/resources_ps2" "$USBDATA/resources"
    # The runtime never lists directories: it reads this index instead.
    "$CMAKE_EXE" -D "INDEX_ROOT=$PWD/bin/ps2/usb/MCBETA/data/resources" -P "cmake/ps2_resource_index.cmake"
    mkdir -p "$USBDATA/irx"
    cp -f "psdevwindows/ps2sdk/iop/irx/audsrv.irx" "$USBDATA/irx/audsrv.irx"
    cp -f "psdevwindows/ps2sdk/iop/irx/usbd.irx" "$USBDATA/irx/usbd.irx"
    cp -f "psdevwindows/ps2sdk/iop/irx/ps2kbd.irx" "$USBDATA/irx/ps2kbd.irx"
    cp -f "psdevwindows/ps2sdk/iop/irx/ps2mouse.irx" "$USBDATA/irx/ps2mouse.irx"
    echo
    echo "Done. Copy the contents of bin/ps2/usb to the root of the USB drive:"
    echo "    $PWD/bin/ps2/usb"
    echo "(the resulting mass:/MCBETA folder works as-is; the name OptiCraftHeritage works too)"
    read -r -p "Press Enter to continue..." || true
    exit 0
fi

"$CMAKE_EXE" --preset ps2-debug -DPS2_ENABLE_SOUND=OFF -DPS2_ENABLE_PERSPECTIVE_TEXTURES=ON -DPS2_RENDER_STATS=OFF -DPS2_ENABLE_VU1_TERRAIN=ON -DMC_LOG_LEVEL=3
"$CMAKE_EXE" --build --preset ps2-debug --parallel
read -r -p "Press Enter to continue..." || true
