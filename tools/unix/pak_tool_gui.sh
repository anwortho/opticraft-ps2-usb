#!/usr/bin/env bash
#
# pak_tool_gui (linux). Mirrors tools/pak_tool_gui.bat.
#
set -e
cd "$(dirname "$0")/.."

python3 "scripts/pak_tool_gui.py" "$@"
