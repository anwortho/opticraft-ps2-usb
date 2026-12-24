#!/usr/bin/env bash
# Fase 0: instala KallistiOS v2.2.2 y el toolchain sh-elf en $DC_ROOT.
# No requiere root. No toca /opt. Se puede repetir: omite lo ya construido.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=env.sh
source "$HERE/env.sh"

KOS_TAG="v2.2.2"
KOS_COMMIT="c23410b3aa1ba6eeb00ac21a0634952edfaa1708"
JOBS="${DC_JOBS:-4}"

need() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "Falta '$1' en PATH. Instalalo antes de continuar." >&2
        exit 1
    }
}

for tool in git make gcc g++ python3 curl; do
    need "$tool"
done

echo "== Dreamcast SDK =="
echo "DC_ROOT    = $DC_ROOT"
echo "KOS_BASE   = $KOS_BASE"
echo "KOS_CC_BASE= $KOS_CC_BASE"
echo "JOBS       = $JOBS"
echo

mkdir -p "$DC_ROOT" "$KOS_PORTS"

if [ ! -d "$KOS_BASE/.git" ]; then
    echo "[1/5] Clonando KallistiOS $KOS_TAG..."
    git clone --branch "$KOS_TAG" --depth 1 \
        https://github.com/KallistiOS/KallistiOS.git "$KOS_BASE"
else
    echo "[1/5] KallistiOS ya existe; no se re-clona."
fi

actual="$(git -C "$KOS_BASE" rev-parse HEAD)"
if [ "$actual" != "$KOS_COMMIT" ]; then
    echo "Aviso: KOS está en $actual, el plan fija $KOS_COMMIT" >&2
    echo "       (la etiqueta $KOS_TAG puede haber avanzado)" >&2
fi

if [ ! -x "$KOS_CC_BASE/bin/sh-elf-gcc" ]; then
    echo "[2/5] Construyendo toolchain sh-elf (45-90 min)..."
    cd "$KOS_BASE/utils/kos-chain"
    cp Makefile.dreamcast.cfg Makefile.cfg
    sed -i "s|^toolchain_path=.*|toolchain_path=$KOS_CC_BASE|" Makefile.cfg
    sed -i "s|^makejobs=.*|makejobs=$JOBS|" Makefile.cfg
    sed -i "s|^enable_objc=.*|enable_objc=0|" Makefile.cfg
    sed -i "s|^enable_objcpp=.*|enable_objcpp=0|" Makefile.cfg
    make
else
    echo "[2/5] Toolchain ya presente."
fi

echo "[3/5] Configurando environ.sh..."
cd "$KOS_BASE"
if [ ! -f environ.sh ]; then
    cp doc/environ.sh.sample environ.sh
fi
sed -i "s|^export KOS_BASE=.*|export KOS_BASE=\"$KOS_BASE\"|" environ.sh
sed -i "s|^export KOS_CC_BASE=.*|export KOS_CC_BASE=\"$KOS_CC_BASE\"|" environ.sh
sed -i "s|^export KOS_PORTS=.*|export KOS_PORTS=\"$KOS_PORTS\"|" environ.sh
sed -i "s|^export DC_TOOLS_BASE=.*|export DC_TOOLS_BASE=\"$DC_TOOLS_BASE\"|" environ.sh

# shellcheck disable=SC1091
source environ.sh

if [ ! -f "$KOS_BASE/lib/dreamcast/libkallisti.a" ]; then
    echo "[4/5] Compilando KallistiOS..."
    make -j"$JOBS"
else
    echo "[4/5] KallistiOS ya compilado."
fi

echo "[5/5] Smoke test: hello.elf"
cd "$KOS_BASE/examples/dreamcast/hello"
make
ELF="$KOS_BASE/examples/dreamcast/hello/hello.elf"
"$HERE/run_headless.sh" "$ELF" 20 8

echo
echo "Fase 0 completa."
echo "Log:  $DC_LOG_DIR/serial.log"
echo "Shot: $DC_LOG_DIR/shot.png"
echo "Siguiente: tools/dreamcast/gate.sh $DC_LOG_DIR/serial.log --hello"
