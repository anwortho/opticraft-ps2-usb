#!/usr/bin/env bash
#
# Nintendo Wii build (linux). Mirrors tools/build wii.bat.
#
# This calls a native cmake. devkitPPC/libogc toolchain paths are expected to
# be discoverable by cmake/wii_toolchain.cmake via the wii-release preset.
#
set -e
cd "$(dirname "$0")/.."

PRESET=wii-release
DOCLEAN=0
DODATA=0
CMAKEARGS=()

# Keywords are recognised in any position; everything else is collected and
# passed on to the configure call. See the usage note in build wii.bat.
for arg in "$@"; do
    case "${arg,,}" in
        clean) DOCLEAN=1 ;;
        game)  PRESET=wii-release ;;
        data)  DODATA=1 ;;
        *)     CMAKEARGS+=("$arg") ;;
    esac
done

# Staging is a plain directory copy, so it is done with cp rather than
# through the cmake `wii-data` target. Works before any build at all.
if [ "$DODATA" = "1" ]; then
    SDDATA="bin/wii/sd/apps/BetaPlusPlus/data"
    echo "Staging assets into $SDDATA ..."
    mkdir -p "$SDDATA"
    cp -r "data/assets" "$SDDATA/assets"
    if [ -d "data/resources" ]; then cp -r "data/resources" "$SDDATA/resources"; fi
    echo
    echo "Done. Point Dolphin's SD Sync Folder at:"
    echo "    $PWD/bin/wii/sd"
    read -r -p "Press Enter to continue..." || true
    exit 0
fi

if [ "$DOCLEAN" = "1" ]; then
    if [ -d "build/$PRESET" ]; then
        echo "Cleaning build/$PRESET ..."
        rm -rf "build/$PRESET"
    fi
fi

echo "Configuring preset $PRESET ..."
if [ ${#CMAKEARGS[@]} -gt 0 ]; then echo "Extra cmake options: ${CMAKEARGS[*]}"; fi

cmake --preset "$PRESET" "${CMAKEARGS[@]}"
cmake --build --preset "$PRESET" --parallel

echo
echo "Done. Deploy: copy bin/wii/sd/* to the root of the SD card."
echo "       Dolphin: open bin/wii/BetaPlusPlus.elf directly."
read -r -p "Press Enter to continue..." || true
