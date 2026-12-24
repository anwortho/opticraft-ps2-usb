#!/usr/bin/env bash
#
# Wrapper: full-game Wii build without logging. Mirrors
# tools/build wii - game NO LOGGING.bat.
#
"$(dirname "$0")/build wii.sh" game -DMC_LOG_LEVEL=0 -DWII_OOM_ERROR_SCREEN=ON -DWII_ENABLE_NETWORK=ON
