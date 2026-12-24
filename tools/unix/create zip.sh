#!/usr/bin/env bash
#
# Create mcrelease.zip (linux). Mirrors tools/create zip.bat.
#
set -e
cd "$(dirname "$0")/.."

rm -f "mcrelease.zip"
7z a mcrelease.zip "src" "cmake" "CMakeLists.txt" "CMakePresets.json" "AGENTS.md"
