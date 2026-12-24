#!/usr/bin/env bash
#
# Wrapper: full-game Wii build. Mirrors tools/build wii - game.bat.
#
"$(dirname "$0")/build wii.sh" game -DWII_LOG_LEVEL=0
