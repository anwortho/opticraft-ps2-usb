#!/usr/bin/env bash
#
# Unpack assets (linux). Mirrors tools/unpack_assets.bat.
#
set -e
cd "$(dirname "$0")/.."

python3 "scripts/unpack_pak.py" "$@"
echo
read -r -p "Press Enter to continue..." || true
