#!/usr/bin/env bash
#
# !!del GUARDA!! (linux). Mirrors tools/!!del GUARDA!!.bat.
# Removes the generated/checked-in build tree from the repo root.
#
set -e
cd "$(dirname "$0")/.."

if [ -d "src" ]; then rm -rf "src"; fi
if [ -d "srcorigjava" ]; then rm -rf "srcorigjava"; fi
if [ -d "cmake" ]; then rm -rf "cmake"; fi

rm -f "CMakeLists.txt"
rm -f "CMakePresets.json"
rm -f "AGENT.MD"
rm -f "CODESTYLE.MD"

echo "Listo."
read -r -p "Press Enter to continue..." || true
