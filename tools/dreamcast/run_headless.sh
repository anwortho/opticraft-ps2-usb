#!/usr/bin/env bash
# Corre un ELF de Dreamcast en Flycast sin abrir ventana en la sesión del usuario.
# Uso: tools/dreamcast/run_headless.sh <elf> [timeout_seg] [segundo_de_captura]
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=env.sh
source "$HERE/env.sh"

ELF="${1:?Uso: run_headless.sh <elf> [timeout_seg] [segundo_de_captura]}"
TIMEOUT="${2:-180}"
SHOT_AT="${3:-10}"
ELF="$(cd "$(dirname "$ELF")" && pwd)/$(basename "$ELF")"

[ -f "$ELF" ] || { echo "No existe: $ELF" >&2; exit 2; }
command -v flycast >/dev/null || { echo "flycast no está en PATH" >&2; exit 2; }
command -v Xvfb    >/dev/null || { echo "Xvfb no está en PATH" >&2; exit 2; }
command -v ffmpeg  >/dev/null || { echo "ffmpeg no está en PATH" >&2; exit 2; }

LOG="$DC_LOG_DIR/serial.log"
SHOT="$DC_LOG_DIR/shot.png"
CODE="$DC_LOG_DIR/exit.code"
rm -f "$LOG" "$SHOT" "$CODE"

# Buscar un display libre.
DISPLAY_NUM="${DC_DISPLAY_NUM:-99}"
while [ -e "/tmp/.X11-unix/X$DISPLAY_NUM" ]; do
    DISPLAY_NUM=$((DISPLAY_NUM + 1))
done
export DISPLAY=":$DISPLAY_NUM"

Xvfb "$DISPLAY" -screen 0 640x480x24 -nolisten tcp >"$DC_LOG_DIR/xvfb.log" 2>&1 &
XVFB_PID=$!

cleanup() {
    kill "$XVFB_PID" 2>/dev/null || true
    wait "$XVFB_PID" 2>/dev/null || true
}
trap cleanup EXIT

for _ in $(seq 1 50); do
    [ -e "/tmp/.X11-unix/X$DISPLAY_NUM" ] && break
    sleep 0.1
done
if [ ! -e "/tmp/.X11-unix/X$DISPLAY_NUM" ]; then
    echo "Xvfb no arrancó; ver $DC_LOG_DIR/xvfb.log" >&2
    exit 3
fi

export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
export LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"

echo "Ejecutando $ELF (timeout ${TIMEOUT}s, captura a los ${SHOT_AT}s)"
set +e
timeout --signal=TERM --kill-after=5 "$TIMEOUT" \
    flycast \
        -config "config:Debug.SerialConsoleEnabled=yes" \
        -config "rend:vsync=no" \
        -config "rend:ShowFPS=no" \
        -config "pvr:AutoSkipFrame=0" \
        -config "ta:skip=0" \
        -config "aica:DSPEnabled=no" \
        "$ELF" >"$LOG" 2>&1 &
GAME_PID=$!
set -e

# Captura sin bloquear la espera del juego.
(
    sleep "$SHOT_AT"
    ffmpeg -loglevel error -y -f x11grab -video_size 640x480 \
        -i "$DISPLAY" -frames:v 1 "$SHOT" >/dev/null 2>&1 || true
) &
SHOT_PID=$!

set +e
wait "$GAME_PID"
STATUS=$?
wait "$SHOT_PID" 2>/dev/null
set -e

echo "$STATUS" >"$CODE"
echo "Flycast terminó con estado $STATUS"
echo "Log:  $LOG"
echo "Shot: $SHOT"

if [ "$STATUS" -eq 124 ] || [ "$STATUS" -eq 137 ]; then
    echo "Aviso: el ELF no llamó a arch_exit() antes del timeout."
fi
exit 0
