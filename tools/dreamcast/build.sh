#!/usr/bin/env bash
# Compila el port. Requiere que exista cmake/dreamcast_toolchain.cmake
# (Fase 1 del plan). Uso: tools/dreamcast/build.sh [release|debug|autotest]
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
# shellcheck source=env.sh
source "$HERE/env.sh"

MODE="${1:-release}"
JOBS="${DC_JOBS:-4}"

case "$MODE" in
    release)  BUILD_TYPE=Release; AUTOTEST=OFF ;;
    debug)    BUILD_TYPE=Debug;   AUTOTEST=OFF ;;
    autotest) BUILD_TYPE=Release; AUTOTEST=ON  ;;
    *) echo "Modo desconocido: $MODE (release|debug|autotest)" >&2; exit 2 ;;
esac

if [ ! -f "$ROOT/cmake/dreamcast_toolchain.cmake" ]; then
    echo "Todavía no existe cmake/dreamcast_toolchain.cmake." >&2
    echo "Es el entregable de la Fase 1; ver tools/dreamcast/PLAN.md" >&2
    exit 1
fi

BUILD="$ROOT/build/dreamcast-$MODE"
cmake -S "$ROOT" -B "$BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/dreamcast_toolchain.cmake" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DDC_AUTOTEST="$AUTOTEST"

cmake --build "$BUILD" -j"$JOBS"
echo "ELF: $BUILD/OptiCraftDC.elf"
