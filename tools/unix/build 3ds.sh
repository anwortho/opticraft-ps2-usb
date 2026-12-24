#!/usr/bin/env bash
#
# Nintendo 3DS build (linux). Mirrors tools/build 3ds.bat.
#
# This calls a native cmake. The 3DS toolchain (devkitARM/libctru) and makerom
# are Windows-oriented; on linux this configures/builds the ELF and attempts to
# package a .cia if a makerom binary is available.
#
# Usage:
#   build 3ds.sh              configure + build + package bin/3ds/OptiCraft.cia
#   build 3ds.sh clean        wipe the build directory first
#   build 3ds.sh data         stage data/ into bin/3ds/sd/opticraft/
#   build 3ds.sh clean data   wipe, rebuild, then stage
#
# Any argument that is not one of those keywords is forwarded verbatim to the
# configure step:
#   build 3ds.sh -DMC_LOG_LEVEL=3
#
set -e
cd "$(dirname "$0")/.."

trap 'echo; echo "BUILD FAILED"; read -r -p "Press Enter to continue..." || true; exit 1' ERR

PRESET=3ds-release
DOCLEAN=0
DODATA=0
CMAKEARGS=()

# Keywords are recognised in any position; everything else is collected and
# passed on to the configure call.
for arg in "$@"; do
    case "${arg,,}" in
        clean) DOCLEAN=1 ;;
        data)  DODATA=1 ;;
        *)     CMAKEARGS+=("$arg") ;;
    esac
done

# Staging is a plain directory copy, so it is done with cp rather than
# through the cmake `3ds-data` target. Works before any build at all. The shape
# matches that target: bin/3ds/sd is an SD-card root, so deploying is a copy
# of its contents.
if [ "$DODATA" = "1" ]; then
    SDDATA="bin/3ds/sd/opticraft"
    echo "Staging assets into $SDDATA ..."
    mkdir -p "$SDDATA"
    if [ -d "data/assets" ]; then
        cp -r "data/assets" "$SDDATA/data/assets"
    fi
    if [ -d "data/resources_ps2" ]; then
        cp -r "data/resources_ps2" "$SDDATA/data/resources"
    fi
    echo
    echo "Done. The game reads sdmc:/opticraft/assets.pak first, so remember to"
    echo "repack it with scripts/make_pak.py when you change the sources."
    echo "Point Azahar's sdmc folder at:  $PWD/bin/3ds/sd"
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
echo "Packaging bin/3ds/OptiCraft.cia ..."

for f in "resources/3ds_cia.rsf" "resources/3ds_banner.bnr" "bin/3ds/OptiCraft.elf" "bin/3ds/OptiCraft.smdh"; do
    if [ ! -e "$f" ]; then
        echo "ERROR: $f not found."
        if [ "$f" = "bin/3ds/OptiCraft.smdh" ]; then
            echo "       The .cia still needs it for the HOME-menu icon and title."
        fi
        exit 1
    fi
done

MAKEROM=$(find_makerom || true)
if [ -z "$MAKEROM" ]; then
    echo "ERROR: makerom not found and it could not be located."
    echo "       The .cia cannot be produced without it (3dstools ships 3dsxtool and"
    echo "       smdhtool only, so makerom is a separate download):"
    echo "         https://github.com/3DSGuy/Project_CTR/releases"
    echo "       Put makerom on PATH, or leave it in tools/.tools/makerom/, then re-run."
    echo "       The .elf/.3dsx/.smdh above are still valid; Azahar can load the"
    echo "       .3dsx directly."
    exit 1
fi

echo "Using makerom: $MAKEROM"
"$MAKEROM" -v -f cia -o "bin/3ds/OptiCraft.cia" -target t -exefslogo \
    -rsf "resources/3ds_cia.rsf" \
    -elf "bin/3ds/OptiCraft.elf" \
    -icon "bin/3ds/OptiCraft.smdh" \
    -banner "resources/3ds_banner.bnr" \
    -major 1 -minor 0 -micro 0

if [ ! -e "bin/3ds/OptiCraft.cia" ]; then
    echo "ERROR: bin/3ds/OptiCraft.cia was not produced."
    exit 1
fi

echo
echo "Done."
echo "   CIA         : bin/3ds/OptiCraft.cia   - install via FBI"
echo "   3DS/Azahar  : File > Open bin/3ds/OptiCraft.3dsx"
echo "   SD assets   : \"build 3ds.sh data\" first, then point Azahar's sdmc at bin/3ds/sd"
read -r -p "Press Enter to continue..." || true

# --- locate makerom ---
# Not part of a devkitPro install: 3dstools ships 3dsxtool and smdhtool only.
# Order is the repo-local copy, then PATH.
find_makerom() {
    local cand
    if [ -x "tools/.tools/makerom/makerom" ]; then
        echo "$PWD/tools/.tools/makerom/makerom"
        return 0
    fi
    cand=$(command -v makerom 2>/dev/null) && [ -n "$cand" ] && { echo "$cand"; return 0; }
    return 1
}
