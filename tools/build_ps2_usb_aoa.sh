#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

export PS2DEV="${PS2DEV:-/usr/local/ps2dev}"
export PS2SDK="${PS2SDK:-$PS2DEV/ps2sdk}"
export GSKIT="${GSKIT:-$PS2DEV/gsKit}"
export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin"

echo "=== [1/3] Building PS2 IOP USB AOA driver (usb_aoa.irx) ==="
make -C ps2_aoa_irx clean all

echo "=== [2/3] Configuring OptiCraft Heritage PS2 (USB AOA Bridge) ==="
cmake -S . -B build/ps2-usb-aoa-release -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=cmake/ps2_toolchain.cmake \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DPLATFORM=PS2 \
    -DPS2DEV="$PS2DEV" \
    -DPS2SDK="$PS2SDK" \
    -DPS2_ENABLE_SOUND=ON \
    -DPS2_ENABLE_VU1_TERRAIN=ON \
    -DPS2_ENABLE_NETWORK=ON \
    -DPS2_USB_AOA_BRIDGE=ON \
    -DMC_LOG_LEVEL=1

echo "=== [3/3] Building OptiCraft.elf ==="
cmake --build build/ps2-usb-aoa-release --parallel

echo ""
echo "Done! Copy bin/ps2/usb/MCBETA/ to mass:/MCBETA/ on your USB flash drive"
echo "alongside assets.pak, then launch OptiCraft.elf from uLaunchELF."
