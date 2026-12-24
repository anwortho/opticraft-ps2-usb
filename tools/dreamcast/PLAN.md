# Plan de port de OptiCraft 105.0 a Sega Dreamcast

**Estado:** plan ejecutable, sin código de juego modificado todavía.
**Base:** `OptiCraftHeritage-105.0` (PS2/Linux, 105.0).
**Target:** Sega Dreamcast (NTR equivalente: SH-4 200 MHz, 16 MB RAM, 8 MB VRAM, PowerVR2, GD-ROM).
**Herramientas:** KallistiOS v2.2.2 + toolchain `sh-elf` GCC 15.2 (perfil `stable`).
**Emulador:** Flycast 2.4 (`/usr/bin/flycast`), headless con Xvfb + llvmpipe.
**Regla:** todo el port vive detrás de `PLATFORM_DREAMCAST`. PS2, Linux y DS no cambian.

---

## 0. Resultado esperado: qué significa "gameplay real"

El port se considera terminado cuando **una partida completa y automatizada** pasa estas puertas en Flycast, sin intervención humana:

| Puerta | Qué se prueba | Criterio medible |
|---|---|---|
| G0 | Toolchain + KOS | Un ELF de prueba imprime `Hello world!` por serial |
| G1 | Motor arranca | Menú principal visible, `DC_MENU_READY`, sin crash |
| G2 | Mundo | Mundo nuevo con semilla fija, `DC_WORLD_READY chunks=...`, terreno visible |
| G3 | Gameplay | Caminar 256 bloques, romper 32, colocar 16, abrir inventario, craftear, guardar y cargar |
| G4 | Rendimiento | `p99 <= 20 ms` a 60 FPS objetivo, `p99 <= 33 ms` en modo 30 FPS, ningún frame `> 50 ms` |
| G5 | Estabilidad | 20 minutos de soak, sin OOM, sin assert, sin fuga de heap |

"Caminar, romper, colocar, inventario, craftear y guardar/cargar" se ejecuta con un **autopiloto compilado** (`DC_AUTOTEST=1`), no con input simulado del emulador. Así el test es determinista y no depende de la ventana ni del mando.

La persistencia se valida en emulador sobre un **ramdisk**. En hardware, el guardado de mundo requiere adaptador SD por serial; la VMU sola (128 KB) no alcanza para un mundo normal y no se va a fingir que alcanza.

---

## 1. Decisiones cerradas

No hay decisiones abiertas en estas áreas:

| Tema | Decisión |
|---|---|
| SDK | KallistiOS `v2.2.2`, commit `c23410b3aa1ba6eeb00ac21a0634952edfaa1708` |
| Toolchain | `kos-chain` perfil `stable`: binutils + GCC 15.2.0 + Newlib, target `sh-elf` |
| ABI de coma flotante | `-m4-single` (si el toolchain lo soporta; fallback automático a `-m4-single-only`) |
| Build | CMake + `$KOS_BASE/utils/cmake/kallistios.toolchain.cmake` |
| Renderer | PVR2 directo (API `dc/pvr.h` de KOS). **No OpenGL, no SDL** |
| Resolución | 640×480, RGB565, 60 Hz; modo 30 Hz automático como fallback |
| Color | 16 bits; texturas 8bpp paletizadas, VQ para texturas grandes |
| Vertex | `pvr_vertex_t` de 32 bytes; submission con store queues (`pvr_dr_target`/`pvr_dr_commit`) |
| Culling | Frustum por sección + caras + grupos de caras + visibilidad BFS por sección |
| Malla | Greedy meshing con merge máximo 16×16 y UV repetida (wrap de PVR) |
| Streaming | Radio visible 3 (7×7 columnas), 2 secciones verticales de 16 bloques centradas en el jugador (32 bloques de altura), cache radio 4 |
| Memoria | ≤ 3.5 MB código, ≤ 9.5 MB heap (malla de chunks ≤ 4 MB), ≤ 7.5 MB VRAM |
| Entidades | 24 mobs vivos, 64 entidades, render a 48 bloques, IA 1/1, 1/4 y 1/8 por distancia |
| Partículas | 64 por capa |
| Luz | Cola de 1024 jobs, 2.5 ms por tick, flood-fill por chunk |
| Audio | AICA 44.1 kHz; SFX ADPCM; música Ogg en streaming (fase 5) |
| Red | Apagada. Sin TLS, sin login, sin multijugador |
| Guardado | Opciones en VMU; mundo en ramdisk (emulador) o SD serial (hardware) |
| Salida | `OptiCraftDC.elf` para Flycast; `.cdi` para hardware |
| Emulador | Flycast 2.4, `-config` transitorio, Xvfb 640×480, sin VSync |

### Por qué PVR directo y no GL

PowerVR2 no es una GPU de shaders ni una implementación completa de OpenGL. La API de KOS (`pvr_*`) entrega listas opacas/translúcidas al Tile Accelerator, con vertex submission por store queues. Usar una capa GL encima agrega copias y state changes que en Dreamcast se pagan caro. El backend correcto es PVR nativo, igual que PS2 usa GS/VU y Wii usa GX.

### Por qué el renderer es el riesgo principal, no el juego

El motor ya está abstraído por `RenderAPI.h` y `RenderTerrainAPI.h`. Lo que hay que escribir es el backend PVR: transformación SH-4, submission, texturas, listas y pacing. El juego, el mundo, el guardado y la GUI ya existen y se compilan.

---

## 2. SDK y toolchain: instalación reproducible

Todo se instala en `$HOME/toolchains/dc` porque `/opt` requiere root y no hay sudo sin contraseña.

```bash
export DC_ROOT="$HOME/toolchains/dc"
export KOS_BASE="$DC_ROOT/kos"
export KOS_CC_BASE="$DC_ROOT/sh-elf"
export KOS_PORTS="$DC_ROOT/kos-ports"
export DC_TOOLS_BASE="$DC_ROOT/bin"
export KOS_ARCH=dreamcast
export KOS_SUBARCH=pristine
export KOS_TOOLCHAIN=gcc
export PATH="$KOS_CC_BASE/bin:$DC_TOOLS_BASE:$PATH"
```

### 2.1 Clonar KOS fijado

```bash
mkdir -p "$DC_ROOT"
cd "$DC_ROOT"
git clone https://github.com/KallistiOS/KallistiOS.git kos
cd kos
git checkout c23410b3aa1ba6eeb00ac21a0634952edfaa1708
```

### 2.2 Construir el toolchain

```bash
cd "$KOS_BASE/utils/kos-chain"
cp Makefile.dreamcast.cfg Makefile.cfg
sed -i "s|^toolchain_path=.*|toolchain_path=$KOS_CC_BASE|" Makefile.cfg
sed -i "s|^makejobs=.*|makejobs=4|" Makefile.cfg
sed -i "s|^enable_objc=.*|enable_objc=0|" Makefile.cfg
sed -i "s|^enable_objcpp=.*|enable_objcpp=0|" Makefile.cfg
make
```

Tiempo esperado: 45–90 minutos a 4 jobs. Es la fase más larga y no depende del port.

**Si falla con el GCC 16.2.1 del host:** cambiar `toolchain_profile=stable` por `toolchain_profile=16.2.0` en `Makefile.cfg` y reintentar. Si vuelve a fallar, usar `toolchain_profile=legacy` (GCC 13.2.0). No se toca el host.

### 2.3 Construir KOS y verificar
```bash
cd "$KOS_BASE"
cp doc/environ.sh.sample environ.sh
sed -i "s|^export KOS_BASE=.*|export KOS_BASE=\"$KOS_BASE\"|" environ.sh
sed -i "s|^export KOS_CC_BASE=.*|export KOS_CC_BASE=\"$KOS_CC_BASE\"|" environ.sh
sed -i "s|^export KOS_PORTS=.*|export KOS_PORTS=\"$KOS_PORTS\"|" environ.sh
sed -i "s|^export DC_TOOLS_BASE=.*|export DC_TOOLS_BASE=\"$DC_TOOLS_BASE\"|" environ.sh
source environ.sh
make -j4
```

Verificación mínima:

```bash
cd "$KOS_BASE/examples/dreamcast/hello"
make
cd "/home/user/OptiCraftHeritage-105.0"
tools/dreamcast/run_headless.sh "$KOS_BASE/examples/dreamcast/hello/hello.elf" 20
```

El script debe mostrar `Hello world!` en el log serial y guardar una captura. Si no aparece, el problema es SCIF/serial, no el juego.

---

## 3. Automatización headless

### 3.1 Flycast

Flycast 2.4 solo acepta `-config` y `-help` por línea de comandos. La configuración transitoria correcta es `seccion:clave=valor`:

```bash
xvfb-run -a -s "-screen 0 640x480x24" \
  flycast \
    -config "config:Debug.SerialConsoleEnabled=yes" \
    -config "rend:vsync=no" \
    -config "rend:ShowFPS=no" \
    "$ELF"
```

Notas verificadas:

- `rend:VSync` no existe; la clave real es `rend:vsync`.
- `Debug:SerialConsoleEnabled` no existe; la clave real es `config:Debug.SerialConsoleEnabled`.
- `audio:Enable` no existe; no hace falta para el test. Si el host no tiene audio, exportar `SDL_AUDIODRIVER=dummy`.
- Flycast detecta `.elf` y lo arranca por REIOS; no hace falta BIOS.
- Xvfb + llvmpipe es suficiente y no interfiere con la sesión del usuario.

### 3.2 Marcadores obligatorios

El binario `DC_AUTOTEST=1` imprime por serial, en orden:

```text
DC_BOOT_OK build=<git> kos=<version>
DC_MENU_READY ms=<n>
DC_WORLD_READY seed=424242 chunks=<n> ms=<n>
DC_PLAYER_MOVE dist=<n> ms=<n>
DC_BLOCK_BREAK id=<n> count=<n>
DC_BLOCK_PLACE id=<n> count=<n>
DC_INVENTORY_OPEN ms=<n>
DC_CRAFT item=<id> ok=1
DC_SAVE_OK bytes=<n> ms=<n>
DC_LOAD_OK chunks=<n> ms=<n>
DC_PERF frames=<n> fps=<n> p50=<n> p95=<n> p99=<n> max=<n> heap=<n> vram=<n>
DC_EXIT_OK code=0
```

`tools/dreamcast/gate.sh` falla si falta cualquiera de esos marcadores o si `p99` supera el umbral.

### 3.3 Captura

Flycast no tiene flag de screenshot por CLI. La captura se toma del framebuffer de Xvfb:

```bash
ffmpeg -y -f x11grab -video_size 640x480 -i :99 -frames:v 1 shot.png
```

El gate verifica que la imagen no sea negra y que tenga más de N colores únicos. Eso detecta "arrancó pero no dibuja".

### 3.4 Secuencia automática

```bash
tools/dreamcast/bootstrap.sh          # Fase 0, una sola vez
tools/dreamcast/build.sh release      # compila el ELF
tools/dreamcast/run_headless.sh bin/dreamcast/OptiCraftDC.elf 120
tools/dreamcast/gate.sh /tmp/opencode/dc-run/serial.log
```

`run_headless.sh` mata Flycast y Xvfb con `trap`, así que no deja procesos colgados.

---

## 4. Arquitectura del port

### 4.1 Árbol nuevo

```text
src/dreamcast/
  main_dreamcast.cpp
  boot/DcBootstrap.{h,cpp}
  automation/DcAutotest.{h,cpp}
  input/DcInput.{h,cpp}
  lwjgl/Display_dc.cpp
  lwjgl/Keyboard_dc.cpp
  lwjgl/Mouse_dc.cpp
  lwjgl/OpenAL_dc.cpp
  platform/RenderAPI_PVR.cpp
  platform/RenderTerrainAPI_PVR.cpp
  platform/InputBackend_DC.cpp
  platform/StorageBackend_DC.cpp
  platform/SoundManager_DC.cpp
  platform/Resources_DC.cpp
  platform/Diagnostics_DC.cpp
  platform/Profiler_DC.cpp
  platform/ClientProfilerBackend_DC.cpp
  platform/ClientPlatformPolicy_DC.cpp
  platform/GameSettingsBackend_DC.cpp
  platform/PlatformUserSettings_DC.cpp
  platform/LegacyControlPromptBackend_DC.cpp
  platform/ScreenshotBackend_DC.cpp
  platform/RenderLightingProfile_DC.cpp
  platform/TextureResidencyPolicy_DC.cpp
  platform/AuthBackend_DC.cpp
  render/DcPvr.{h,cpp}
  render/DcPvrVertex.h
  render/DcTexture.{h,cpp}
  render/DcTerrainMesh.{h,cpp}
  render/DcTerrainRenderer.{h,cpp}
  render/DcGreedyMesh.{h,cpp}
  render/DcSectionVisibility.{h,cpp}
  render/DcMeshSort.{h,cpp}
  render/DcFramePacing.{h,cpp}
  storage/DcStorage.{h,cpp}
  system/DcPerf.{h,cpp}
  tuning/DcWorldTuning.h
  tuning/DcRenderTuning.h
```

### 4.2 Build

- `cmake/dreamcast_toolchain.cmake`: wrapper que incluye el toolchain de KOS y define `DREAMCAST=YES`.
- `cmake/dreamcast.cmake`: rama de build, selección de fuentes, target `OptiCraftDC`, opciones `DC_AUTOTEST`, `DC_LOWRES`, `DC_ENABLE_SOUND`, `DC_ENABLE_NETWORK=OFF`.
- `CMakeLists.txt`: rama nueva antes de `enable_testing()`, con `return()`.
- `cmake/SourceSelection.cmake`: agregar `PVR` y `DC` a los patrones de backends.
- `CMakePresets.json`: presets `dreamcast-release`, `dreamcast-debug`, `dreamcast-autotest`.

### 4.3 Plataforma

En `src/platform/PlatformConfig.h`:

```c
#define PLATFORM_DREAMCAST 1
```

Y las políticas de consola:

- `PLATFORM_BOUNDED_WORLD 1`
- `PLATFORM_CONSOLE_LOW 0` (SH-4 tiene FPU real y 200 MHz)
- `PLATFORM_THROTTLE_ENTITY_AI 1`
- `PLATFORM_DIRECT_ANALOG_MOVEMENT 1`
- `PLATFORM_ASYNC_CHUNK_GENERATION 0` (generación incremental en el tick, como PS2)
- `PLATFORM_ENABLE_GREEDY_MESH 1`
- `PLATFORM_CPU_SECTION_OCCLUSION 1`
- `PLATFORM_FAST_REGION_COMPRESSION 0` (zlib solo en guardado, con presupuesto)
- `PLATFORM_LOCAL_RESOURCES_ONLY 1`

### 4.4 Renderer PVR

Dos capas, como en PS2:

1. **`RenderAPI_PVR`**: GUI, entidades, partículas, texto, cielo. Emula la API inmediata pero acumula vértices en un buffer y los envía en tiras. Nada de `pvr_prim` por vértice individual.
2. **`RenderTerrainAPI_PVR`**: terreno. Implementa los mismos hooks que PS2 (`renderTerrainCache*`, `renderTerrainDrawSection`, `renderTerrainGreedyMeshFace`). Cada sección tiene un mesh propio en RAM con vértices PVR de 32 bytes y grupos de caras; se envía con store queues.

Formato de sección:

- Vértices en espacio de mundo, `pvr_vertex_t`.
- UVs repetidas (`u/v` fuera de 0..1) y textura con wrap.
- Color por vértice para luz de bloque/cielo.
- Grupos de caras por tile y por dirección para culling barato.
- Sin índices: PVR consume tiras; el mesh se emite como `PVR_CMD_VERTEX` + `PVR_CMD_VERTEX_EOL`.

Esto reemplaza el `v16/t16` de DS: en PVR no hay ganancia en empaquetar a 16 bits porque el TA consume floats de 32 bits y la conversión costaría más que el ancho de banda ahorrado.

### 4.5 Texturas

- Atlas de terreno: 2 páginas de 256×256 a 8bpp = 128 KB + paletas.
- Atlas de GUI: 256×256 a 8bpp = 64 KB.
- Skins/entidades: 256×256 a 8bpp.
- VQ para texturas grandes de menú o skybox.
- Mipmaps en terreno: reducen bandwidth y shimmer; el PVR los genera/soporta.
- Filtrado: bilineal en GUI, punto en terreno para look Minecraft.
- Fog de hardware para ocultar el borde de 48 bloques.

### 4.5.1 Assets

- `assets.pak` actual: **213 MB**. Entra en un GD-ROM de 1.2 GB.
- `newfeatures.pak`: **195 KB**. Va al lado del ELF.
- Se leen por ISO9660 desde el disco; no se descomprimen en RAM.
- El árbol del disco queda: `1ST_READ.BIN`, `assets.pak`, `newfeatures.pak`, `data/`.
- Si el paquete crece por encima de 1.0 GB, se recortan música e idiomas antes que texturas o contenido.

### 4.6 Streaming y memoria

- Radio visible: 3 chunks (7×7 = 49 columnas).
- 2 secciones verticales de 16 bloques centradas en el jugador (32 bloques de altura); las cuevas fuera de esa banda no se mallan, igual que en PS2.
- Cache radio 4; unload radio 5.
- Presupuesto de malla: 4 ms/frame, 8 ms urgente, paso de 1 ms.
- Generación: 4 ms/tick, 2 ms/frame.
- Límite de malla residente: 4 MB; si se supera, se descargan primero las secciones fuera de vista.
- Heap total: 9.5 MB, del cual la malla de chunks es un subconjunto (≤ 4 MB).

---

## 5. Matriz de optimizaciones DS/NTR aplicadas a Dreamcast

Esta es la decisión técnica central: **no se copia el archivo de tuning NTR**. Se porta el método y las técnicas que siguen teniendo sentido en PVR2.

| # | Técnica del perfil DS/NTR | ¿Ya en 105.0? | Decisión para Dreamcast | Implementación concreta |
|---|---|---|---|---|
| 1 | Presupuesto por fase (tick, gen, malla, draw, swap) | Sí (PS2) | **Adoptar** | `DcFramePacing` + contadores en `DcPerf` |
| 2 | Build incremental por slices con deadline | Sí (PS2) | **Adoptar** | 4 ms/frame; 8 ms urgente; 1 ms por paso |
| 3 | Greedy meshing de cubos opacos | Sí (PS2) | **Adoptar** | `DcGreedyMesh`, merge 16×16 |
| 4 | Texturas por tile para merges grandes | No | **Adoptar** | Wrap de PVR por textura; UV > 1 |
| 5 | Merge de agua/hielo quietos | Sí (PS2, opcional) | **Adoptar** | Igual que PS2, con test de costuras |
| 6 | Visibilidad BFS por sección | Sí (PS2) | **Adoptar** | `DcSectionVisibility`, cache por frame |
| 7 | Culling de frustum, caras y clusters | Sí (PS2) | **Adoptar** | Grupos de caras + AABB de sección |
| 8 | Repack de mesh capturado a v16/t16 | No | **Rechazar** | PVR usa float32; se usa vertex buffer nativo |
| 9 | VBlank slack para construir mallas | Sí (PS2) | **Adaptar** | Construir después de `pvr_scene_finish()`, mientras el PVR dibuja |
| 10 | Pacing fijo a 30 FPS | Sí (PS2) | **Adoptar como fallback** | 60 FPS objetivo; 30 si p99 > 20 ms |
| 11 | Cache de iconos de GUI | Parcial | **Adoptar** | Cache por época de textura |
| 12 | Flood-fill de luz por chunk | Sí (PS2) | **Adoptar** | Cola de 1024 jobs, 2.5 ms |
| 13 | Caps de mobs, IA y pathfinding | Sí (PS2) | **Adaptar** | 24 mobs, IA 1/1, 1/4, 1/8 |
| 14 | 4 partículas por capa | Sí (PS2) | **Adaptar** | 64 por capa |
| 15 | Tessellator de 12 KB | No | **Adaptar** | 64 KB inicial, crecimiento limitado |
| 16 | Una sola columna de chunks | No | **Rechazar** | 7×7, cache 9×9 |
| 17 | Sin cuevas, ravines, estructuras, dungeons, lagos | No | **Rechazar** | Mundo completo; el SH-4 puede |
| 18 | Atlas 8bpp + cache de texturas | Sí (PS2) | **Adoptar** | Paletas PVR, VQ opcional |
| 19 | Compresión de chunks en ARM7 | No | **Rechazar** | AICA no es coprocesador de datos; zlib en SH-4 solo al guardar |
| 20 | `ntr_std`, `-fno-exceptions` | No | **Rechazar** | KOS/newlib con libstdc++ completo; no hace falta |
| 21 | `-Os`, LTO, `--gc-sections` | Parcial | **Adaptar** | `-O2` + LTO + `--gc-sections`; `-Os` solo si el ELF no entra |
| 22 | FIFO nativo / submission sin llamadas por vértice | No | **Adoptar (análogo)** | `pvr_dr_target` + `sq_flush` |
| 23 | Mipmaps | No | **Añadir (ventaja DC)** | Terreno y GUI |
| 24 | Fog de hardware | No | **Añadir (ventaja DC)** | Oculta el borde de 48 bloques |

### Lo que se toma del DS aunque 105.0 ya tenga PS2

- **La disciplina de presupuestar todo**: nada de "generar un chunk entero en un frame".
- **El principio de que la geometría invisible no se construye**: culling antes de malla, no después.
- **La prioridad al coste de replay**: en DS era el FIFO; en Dreamcast es la transformación SH-4 + submission TA. Greedy y culling atacan exactamente eso.
- **Los flags de A/B por feature**: `DC_ENABLE_GREEDY`, `DC_CPU_SECTION_OCCLUSION`, `DC_VBLANK_BUILD`, etc., para poder medir y revertir.

### Lo que no se toma, y por qué

- **Recortes de contenido**: eran una decisión de producto para 4 MB, no una optimización. Dreamcast tiene 4× RAM y FPU.
- **Una columna**: con 16 MB se puede sostener 7×7; empezar en una columna sería desperdiciar la consola.
- **v16/t16**: el PVR no lo necesita y la conversión cuesta CPU.
- **ARM7**: el AICA es DSP de audio, no un segundo CPU de propósito general.
- **30 FPS como default**: el SH-4 a 200 MHz con FPU puede apuntar a 60; 30 es la red de seguridad.

---

## 6. Fases de ejecución

Cada fase termina con un gate automático. No se avanza si el gate falla.

### Fase 0 — SDK y smoke test (2–4 h de reloj, 30 min de agente)

Entregables:

- Toolchain `sh-elf` funcionando.
- KOS compilado.
- `hello.elf` corriendo en Flycast headless con serial y captura.

Gate G0:

```bash
tools/dreamcast/run_headless.sh "$KOS_BASE/examples/dreamcast/hello/hello.elf" 20
tools/dreamcast/gate.sh /tmp/opencode/dc-run/serial.log --hello
```

Criterio: `Hello world!` en el log. La captura gráfica se exige a partir de G1.

### Fase 1 — Esqueleto de plataforma (8–12 h)

Tareas:

1. `cmake/dreamcast_toolchain.cmake` y `cmake/dreamcast.cmake`.
2. `PLATFORM_DREAMCAST` en `PlatformConfig.h`.
3. `main_dreamcast.cpp` + `DcBootstrap` (init KOS, PVR, Maple, timer, serial).
4. `Display_dc.cpp` con `pvr_scene_begin` / `pvr_scene_finish` y swap.
5. `DcPerf` con `timer_us_gettime64()` y contadores de frame.
6. `DcAutotest` mínimo: imprime `DC_BOOT_OK` y sale con `arch_exit()`.

Gate G1: `DC_BOOT_OK` + captura no negra + `DC_EXIT_OK`.

```bash
tools/dreamcast/gate.sh "$DC_LOG_DIR/serial.log" --boot
```

### Fase 2 — GUI 2D en PVR (8–12 h)

Tareas:

1. `RenderAPI_PVR`: texturas, quads, blend, alpha test, matrices 2D.
2. Carga de `assets.pak` desde ISO9660/GD-ROM o desde el disco de desarrollo.
3. Fuente, botones, fondo de menú, iconos.
4. `InputBackend_DC`: mando Maple, stick analógico, gatillos, botones.
5. `ScreenshotBackend_DC` y `Diagnostics_DC`.

Gate G2: `DC_MENU_READY`; captura con menú legible; input simulado navega el menú.

```bash
tools/dreamcast/gate.sh "$DC_LOG_DIR/serial.log" --menu
```

### Fase 3 — Terreno 3D en PVR (16–24 h)

Tareas:

1. `DcPvr`: estado PVR, listas opaca/translúcida, headers, niebla, depth.
2. `DcTerrainMesh`: buffer de vértices, grupos de caras, publicación.
3. `DcTerrainRenderer`: transformación SH-4, submission por store queues.
4. `DcGreedyMesh`: portar el algoritmo de PS2/DS; UV con wrap.
5. `DcSectionVisibility` y culling de secciones.
6. `RenderTerrainAPI_PVR` conectado a `WorldRenderer`.

Gate G3: `DC_WORLD_READY`; captura con terreno, cielo y HUD; sin caras faltantes ni texturas negras.

```bash
tools/dreamcast/gate.sh "$DC_LOG_DIR/serial.log" --world
```

### Fase 4 — Gameplay y streaming (16–24 h)

Tareas:

1. Streaming de chunks con presupuestos (gen 4 ms/tick, malla 4 ms/frame).
2. `StorageBackend_DC`: assets read-only + ramdisk + VMU de opciones.
3. Guardado/carga de mundo en ramdisk; formato compatible con 105.0.
4. Entidades, mobs, partículas, clima, día/noche.
5. Crafteo, inventario, cofres, horno.
6. `DcAutotest` completo: caminar, romper, colocar, craftear, guardar, cargar.

Gate G4: `DC_PLAYER_MOVE`, `DC_BLOCK_BREAK`, `DC_BLOCK_PLACE`, `DC_SAVE_OK`, `DC_LOAD_OK`.

### Fase 5 — Audio y pulido (8–12 h)

Tareas:

1. `SoundManager_DC` con AICA: SFX ADPCM, música Ogg en streaming.
2. Mezcla de volúmenes y pausa.
3. Ajustes de video: distancia, FPS, niebla.
4. Controles y prompts.

Para Ogg, clonar `https://github.com/KallistiOS/kos-ports.git` en `$KOS_PORTS` y compilar `libogg`/`libvorbis` con el entorno de KOS. Si el tiempo aprieta, la música se puede omitir: los SFX ADPCM no necesitan kos-ports.

Gate G5: audio audible en Flycast, sin underruns; menú de opciones funcional.

### Fase 6 — Optimización y rendimiento (12–16 h)

Tareas:

1. Medir con `DC_PERF` en 3 escenas: superficie, cueva, Nether.
2. Aplicar en orden: culling → greedy → presupuesto de malla → luz → entidades → memoria.
3. A/B de cada flag.
4. Ajustar radio y FPS según los umbrales de la sección 7.

Gate G6: `p99 <= 20 ms` a 60 FPS o `p99 <= 33 ms` a 30 FPS; sin frame > 50 ms.

### Fase 7 — Soak y hardware (8 h + validación externa)

Tareas:

1. Soak de 20 minutos con autopiloto.
2. Prueba de carga/guardado repetida 20 veces.
3. Empaquetado `.cdi` con `mkdcdisc` (https://gitlab.com/simulant/mkdcdisc, requiere meson/ninja) o `cdi4dc`.
4. Prueba en Dreamcast real: GD-ROM/ODE, mando, VMU, audio, tiempos.

Gate G7: 20 minutos sin crash ni fuga; `.cdi` arranca en hardware.

---

## 7. Presupuestos y umbrales de decisión

### Frame a 60 FPS (16.67 ms)

| Fase | Presupuesto |
|---|---:|
| Input / OS | 0.5 ms |
| Tick de mundo (amortizado) | 1.5 ms |
| Generación de chunks | 2.0 ms |
| Construcción de malla | 4.0 ms |
| Preparación de entidades | 2.0 ms |
| Submission PVR | 4.0 ms |
| Slack | 2.6 ms |

### Frame a 30 FPS (33.33 ms)

Los mismos presupuestos se duplican; la generación y la malla pueden usar hasta 8 ms cada una.

### Reglas de degradación

Se aplican en este orden, una por vez, midiendo después de cada cambio:

1. Si `p99 > 20 ms` a radio 3: bajar a radio 2 (5×5).
2. Si sigue: activar modo 30 FPS.
3. Si sigue: bajar resolución interna a 320×240 (opción `DC_LOWRES`).
4. Si sigue: reducir partículas y entidades a la mitad.
5. Nunca: quitar cuevas, estructuras o contenido. Eso no es una optimización.

### Memoria

| Bucket | Límite |
|---|---:|
| Código + rodata | 3.5 MB |
| Heap del juego (incluye malla ≤ 4 MB) | 9.5 MB |
| Buffers de guardado | 0.5 MB |
| Pilas + KOS | 1.0 MB |
| **Total RAM** | **≤ 14.5 MB de 16 MB** |
| Framebuffers | 1.2 MB |
| Vertex buffers + bins | 1.5 MB |
| Atlases + paletas | 0.4 MB |
| Skins/entidades | 1.0 MB |
| VQ / varios | 1.0 MB |
| **Total VRAM** | **≤ 7.5 MB de 8 MB** |

---

## 8. Riesgos y mitigaciones

| Riesgo | Probabilidad | Impacto | Mitigación |
|---|---|---|---|
| El toolchain no compila con GCC 16 del host | Media | Alto | Perfil `16.2.0`, luego `legacy` (GCC 13) |
| El port no entra en 16 MB | Media | Alto | Medir desde Fase 1; recortar cache de chunks antes que contenido |
| PVR no soporta el formato de textura actual | Alta | Medio | Convertir assets a 8bpp/paletas/VQ en el build; atlas separado |
| Submission por vértice demasiado lenta | Alta | Alto | `pvr_dr_target` + store queues; lotes de 32 bytes |
| Transformación SH-4 cuesta más que en PS2 | Media | Alto | Greedy 16×16, culling, radio 3, 30 FPS fallback |
| Guardado de mundo no cabe en VMU | Alta | Medio | Ramdisk en emulador; SD serial en hardware; documentar |
| Flycast no refleja el rendimiento real | Alta | Medio | Medir trabajo (vértices, draws, ms de build), no solo FPS; gate final en hardware |
| Assets de 213 MB no entran en GD-ROM | Baja | Bajo | Entran en 1.2 GB; si crece, quitar música/idiomas |
| Audio AICA con underruns | Media | Bajo | ADPCM, buffers grandes, streaming con doble buffer |
| Sin hardware para validar | Alta | Medio | Flycast para todo lo funcional; hardware para el gate final |

---

## 9. Contrato de no regresión

- Todo el código nuevo está bajo `src/dreamcast/` y `PLATFORM_DREAMCAST`.
- No se toca `src/ps2/`, `src/wii/`, `src/3ds/`, `src/psp/` ni el tuning de PS2.
- No se cambia el comportamiento de PS2/Linux.
- No se actualiza el repo público ni el `.7z` sin pedido explícito.
- Antes de cada merge: compilar PS2 release y correr los tests existentes.
- Los assets de Dreamcast se generan en `build/dreamcast/assets/`; no se sobreescriben los de PS2.

---

## 10. Orden de ejecución inmediato

1. Ejecutar `tools/dreamcast/bootstrap.sh` (Fase 0).
2. Verificar `hello.elf` en Flycast headless.
3. Crear `cmake/dreamcast_toolchain.cmake` y `cmake/dreamcast.cmake`.
4. Compilar un `main_dreamcast.cpp` mínimo que imprima `DC_BOOT_OK`.
5. Recién entonces empezar el backend PVR.

El primer hito visible no es "Minecraft en Dreamcast": es **un ELF que arranca, imprime por serial y deja una captura**. A partir de ahí, cada fase agrega una capa y tiene un gate que se puede ejecutar solo.

---

## Anexo A — Comandos de referencia

```bash
# Entorno
source "$HOME/toolchains/dc/kos/environ.sh"

# Build del port
cmake -S . -B build/dreamcast-release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/dreamcast_toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DDC_AUTOTEST=ON
cmake --build build/dreamcast-release -j4

# Ejecución headless
tools/dreamcast/run_headless.sh \
  build/dreamcast-release/OptiCraftDC.elf 180

# Gate
tools/dreamcast/gate.sh /tmp/opencode/dc-run/serial.log
```

## Anexo B — Formato del reporte de rendimiento

```text
DC_PERF scene=surface frames=1800 fps=59.8 p50=15.1 p95=17.9 p99=19.4 max=24.8 \
  tick=1.4 gen=1.8 mesh=3.7 entities=1.9 submit=3.4 heap=8120KB vram=6120KB \
  draws=142 verts=184320 chunks=49 sections=98 builds=3
```

Ese formato es el que consume `gate.sh` y el que se compara entre commits.
