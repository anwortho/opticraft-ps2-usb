#!/usr/bin/env bash
#
# PSP build (linux). Mirrors tools/build psp.bat, minus the Windows-only WSL
# launcher and PPSSPP memstick deployment (those paths are Windows-specific).
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    echo "Cleaning PSP build directory..."
    rm -rf build/psp /tmp/opticraft_psp_build
    echo "Clean complete."
    exit 0
fi

echo "==================================================="
echo "  OptiCraft Heritage Edition: PSP Build (linux)"
echo "==================================================="

bash "$(dirname "$0")/../build_psp.sh"

echo "==================================================="
echo "  Build successful!"
echo "==================================================="
