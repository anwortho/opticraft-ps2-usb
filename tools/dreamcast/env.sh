#!/usr/bin/env bash
# Entorno del port de OptiCraft a Dreamcast (KallistiOS).
# Uso: source tools/dreamcast/env.sh

export DC_ROOT="${DC_ROOT:-$HOME/toolchains/dc}"
export KOS_BASE="${KOS_BASE:-$DC_ROOT/kos}"
export KOS_CC_BASE="${KOS_CC_BASE:-$DC_ROOT/sh-elf}"
export KOS_PORTS="${KOS_PORTS:-$DC_ROOT/kos-ports}"
export DC_TOOLS_BASE="${DC_TOOLS_BASE:-$DC_ROOT/bin}"

export KOS_TOOLCHAIN="${KOS_TOOLCHAIN:-gcc}"
export KOS_ARCH="${KOS_ARCH:-dreamcast}"
export KOS_SUBARCH="${KOS_SUBARCH:-pristine}"
export KOS_CMAKE_TOOLCHAIN="${KOS_BASE}/utils/cmake/kallistios.toolchain.cmake"

mkdir -p "$DC_TOOLS_BASE" "$KOS_PORTS" 2>/dev/null || true

case ":$PATH:" in
    *":$KOS_CC_BASE/bin:"*) ;;
    *) export PATH="$KOS_CC_BASE/bin:$DC_TOOLS_BASE:$PATH" ;;
esac

export DC_LOG_DIR="${DC_LOG_DIR:-/tmp/opencode/dc-run}"
mkdir -p "$DC_LOG_DIR"
