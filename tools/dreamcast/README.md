# Dreamcast port automation

Scripts del plan `tools/dreamcast/PLAN.md`. No tocan PS2, Linux ni DS.

| Script | Qué hace |
|---|---|
| `env.sh` | Exporta `DC_ROOT`, `KOS_BASE`, `KOS_CC_BASE`, `KOS_PORTS`, `PATH` |
| `bootstrap.sh` | Instala KOS v2.2.2 + toolchain `sh-elf` + compila `hello.elf` |
| `build.sh` | Configura y compila `OptiCraftDC.elf` (Fase 1+) |
| `run_headless.sh` | Corre un ELF en Flycast bajo Xvfb, guarda serial y captura |
| `gate.sh` | Verifica marcadores, p99 y captura; modos `--hello`, `--boot`, `--menu`, `--world` o full |

Flujo:

```bash
tools/dreamcast/bootstrap.sh
tools/dreamcast/build.sh autotest
tools/dreamcast/run_headless.sh build/dreamcast-autotest/OptiCraftDC.elf 180
tools/dreamcast/gate.sh /tmp/opencode/dc-run/serial.log
```

Salidas en `/tmp/opencode/dc-run/`:

- `serial.log` — consola serial de la VM + log de Flycast
- `shot.png` — captura de Xvfb a los N segundos
- `exit.code` — código de salida de Flycast (`124` = timeout)
- `xvfb.log` — diagnóstico de Xvfb

El display se elige libre (empieza en `:99`) y se libera con `trap`; no interrumpe la sesión del usuario.
