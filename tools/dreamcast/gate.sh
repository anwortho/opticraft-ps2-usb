#!/usr/bin/env bash
# Verifica el resultado de una corrida headless.
# Uso: tools/dreamcast/gate.sh [log] [--hello|--boot|--menu|--world]
# Sin modo: exige el set completo de gameplay + p99.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=env.sh
source "$HERE/env.sh"

LOG="${1:-$DC_LOG_DIR/serial.log}"
MODE="${2:-}"
[ -f "$LOG" ] || { echo "No existe el log: $LOG" >&2; exit 2; }

fail=0
ok()  { printf '  OK   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fail=1; }

check_marker() {
    grep -q "$1" "$LOG" && ok "$1" || bad "$1"
}

echo "Gate: $LOG (${MODE:-full})"

case "$MODE" in
    --hello)
        grep -q "Hello world!" "$LOG" && ok "Hello world!" || bad "Hello world!"
        ;;
    --boot)
        check_marker DC_BOOT_OK
        check_marker DC_EXIT_OK
        ;;
    --menu)
        check_marker DC_BOOT_OK
        check_marker DC_MENU_READY
        check_marker DC_EXIT_OK
        ;;
    --world)
        check_marker DC_BOOT_OK
        check_marker DC_MENU_READY
        check_marker DC_WORLD_READY
        check_marker DC_EXIT_OK
        ;;
    *)
        for marker in \
            DC_BOOT_OK DC_MENU_READY DC_WORLD_READY \
            DC_PLAYER_MOVE DC_BLOCK_BREAK DC_BLOCK_PLACE \
            DC_INVENTORY_OPEN DC_CRAFT DC_SAVE_OK DC_LOAD_OK \
            DC_PERF DC_EXIT_OK
        do
            check_marker "$marker"
        done

        p99="$(sed -n 's/.*DC_PERF .*p99=\([0-9.]*\).*/\1/p' "$LOG" | tail -1)"
        if [ -n "$p99" ]; then
            awk -v v="$p99" 'BEGIN { exit !(v <= 20.0) }' \
                && ok "p99=${p99}ms <= 20ms" \
                || bad "p99=${p99}ms > 20ms"
        else
            bad "p99 (sin dato)"
        fi
        ;;
esac

if grep -qiE "segmentation fault|assertion.*failed|out of memory|kernel panic|exception" "$LOG"; then
    bad "sin crash/OOM"
else
    ok "sin crash/OOM"
fi

SHOT="$DC_LOG_DIR/shot.png"
if [ "$MODE" = "--hello" ]; then
    : # el hello de KOS no dibuja; el gate gráfico empieza en --boot
elif [ -f "$SHOT" ]; then
    if python3 - "$SHOT" <<'PY'
import sys
from PIL import Image, ImageStat
im = Image.open(sys.argv[1]).convert("RGB")
stat = ImageStat.Stat(im)
mean = sum(stat.mean) / 3.0
spread = max(stat.stddev)
raise SystemExit(0 if mean > 3.0 and spread > 2.0 else 1)
PY
    then
        ok "captura no negra"
    else
        bad "captura no negra"
    fi
else
    bad "captura presente"
fi

if [ "$fail" -ne 0 ]; then
    echo "GATE: FAIL"
    exit 1
fi
echo "GATE: PASS"
