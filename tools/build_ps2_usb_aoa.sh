#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

echo "=== [1/3] Building PS2 IOP USB AOA driver (usb_aoa.irx) ==="
if [ -z "${PS2SDK:-}" ]; then
    echo "ERROR: PS2SDK environment variable is not set. Source your ps2dev profile first."
    exit 1
fi
make -C ps2_aoa_irx clean all

echo "=== [2/3] Configuring OptiCraft Heritage PS2 (USB AOA Bridge) ==="
cmake --preset ps2-usb-aoa-release \
    -DPS2DEV="${PS2DEV:-/usr/local/ps2dev}" \
    -DPS2SDK="${PS2SDK}"

echo "=== [3/3] Building OptiCraft.elf ==="
cmake --build --preset ps2-usb-aoa-release --parallel

echo ""
echo "Done! Copy bin/ps2/usb/MCBETA/ to mass:/MCBETA/ on your USB flash drive"
echo "alongside assets.pak, then launch OptiCraft.elf from uLaunchELF."
