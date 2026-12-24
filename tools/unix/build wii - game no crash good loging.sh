#!/usr/bin/env bash
#
# Wrapper: full-game Wii build with logging and network. Mirrors
# tools/build wii - game no crash good loging.bat.
#
"$(dirname "$0")/build wii.sh" game -DWII_LOG_LEVEL=2 -DWII_OOM_ERROR_SCREEN=ON -DWII_ENABLE_NETWORK=ON
