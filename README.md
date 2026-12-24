
<p align="center">
  <img src="https://ocheritage.vercel.app/images/title.png" width="480" alt="LiberNT">
</p>

<div align="center">

# [OptiCraft Heritage](https://ocheritage.vercel.app/)
### We don't love Java, Revive classic-era

**Older versions of Minecraft might have something special about them.**

</div>

> [!NOTE]
> ### Independent Clean-Room Architecture & Original Implementation
>
> **OptiCraft Heritage is an entirely independent, clean-room C++ reimplementation** engineered from the ground up to bring classic voxel sandbox gameplay to constrained and legacy console hardware.
>
> - **Zero Proprietary Code:** This repository contains **no proprietary source code, decompiled binaries, or protected assets** from Mojang Studios, Microsoft, or 4J Studios.
> - **Substantially Distinct Runtime:** The custom engine architecture, custom memory allocators, input dispatchers, networking subsystems, and bespoke hardware-level rendering pipelines (PS2 VU1/GS, Wii GX, 3DS PICA200, PC OpenGL) represent original technical engineering.
> - **Observable Behavioral Compatibility:** Gameplay parity and protocol interoperation are achieved strictly through observable behavior, documented community standards, and independently authored logic, making the codebase structurally distinct, compliant, and legitimate.

OptiCraft Heritage is a heavily modified, clean-room C++ implementation of classic Minecraft-era gameplay designed around portability, low-end hardware, and console-specific optimization.

This repository is not intended to be a line-for-line source translation. The runtime, platform layers, rendering paths, input backends, storage systems, user interface, asset loading, memory policies, and console support have been extensively reworked and written for the needs of this project.

## Project goals

- Keep the implementation portable across desktop PC, PlayStation 2, Nintendo Wii, and Nintendo 3DS.
- Preserve the intended classic gameplay and visual behavior where practical while allowing platform-specific adaptations.
- Run on constrained hardware through aggressive memory, rendering, chunk, and asset-loading optimizations.
- Keep platform code isolated behind explicit backends instead of scattering host-specific logic through the game code.
- Maintain a debuggable and production-oriented C++17 codebase.

## Clean-room implementation

OptiCraft Heritage is developed as a clean-room implementation. The project code is independently implemented in C/C++ and is heavily modified around its own runtime and platform architecture.

The project does not rely on original proprietary game source code as part of its implementation. Compatibility-oriented behavior may be reproduced from observable behavior, documented formats, protocol behavior, and independently developed interfaces.

This project is not affiliated with, endorsed by, or sponsored by Mojang Studios or Microsoft.

## Supported targets

### PC (Windows, Linux, macOS)

The desktop build uses GLFW (window, OpenGL context, keyboard/mouse), OpenAL-soft (audio output) and SDL3 (gamepad input only), plus OpenGL and the shared platform abstraction layer. It is continuously built on Windows (x64, x86, and ARM64, across GCC, Clang, and MSVC toolchains, including a legacy low-end x86 profile and CPU-tuned variants), Linux (x64, x86, ARM64, and ARMv7 with GCC, plus x86_64-v3/Zen-tuned profiles), and macOS (ARM64 and x64 with Clang).

A dedicated 32-bit legacy profile is available for older SSE2-class CPUs and legacy OpenGL hardware.

### PlayStation 2

The PS2 build uses a native platform backend with PS2SDK support, GS-specific rendering, console-aware memory policies, asynchronous asset loading, platform storage, controller input, and optional VU-assisted terrain paths.

The expected USB application directory is:

```text
mass:/OptiCraftHeritage/
```

The folder name is flexible: `MCBETA/` at the drive root -- what the Windows build scripts stage under `bin\ps2\usb\` -- and the same contents nested one level deeper (for example `mass:/OptiCraftHeritage/MCBETA/`) are found as well. The boot search probes these names directly before falling back to scanning the device.

#### PS2 USB keyboard, mouse and chat

A USB keyboard and mouse plugged into the console work alongside the pad, with no setup and no toggles: `usbd.irx`, `ps2kbd.irx` and `ps2mouse.irx` ship in `data/irx` and come up at boot (the USB stack is only loaded when it is not already running, so a USB boot keeps the launcher's system-wide stack untouched). The keyboard is read raw and mapped to the US layout — letters with Shift and Caps Lock, the number row, symbols and the keypad, Backspace/Delete/arrows with auto-repeat — and feeds the same event queue the pad and the on-screen keyboard use. While playing, WASD/Space/Shift and E/Q/C are sent as whatever the Controls screen has bound to the matching action, so keyboard play follows the pad's bindings, and T opens the chat. The mouse drives the same two paths the right stick drives: the menu cursor while a screen is open and the camera while playing, with left/right click matching R2/L2 and the wheel matching L1/R1.

The pad-driven screens — the legacy-UI main menu, pause and options, which navigate with latched pad presses instead of a pointer — take both devices as a virtual pad too: keyboard arrows or WASD move, Enter or Space confirms, Esc goes back and Page Up/Down change pages, while the mouse wheel scrolls the selection, the left button confirms and the right one goes back. The save-location and format prompts at boot answer to them the same way (arrows/A-D or the wheel choose, Enter/Space or the left click confirms, Esc cancels, Tab toggles the language).

#### PS2 Tuning menu

The PS2 build adds a **Tuning** screen (Legacy Video Options → "PS2 Tuning...", or Java Video Settings → "Tuning") that exposes the console performance knobs at runtime instead of only as compile-time macros. Live budgets (frame pacing, mesh/generation/lighting slices), mesh-memory caps, entity/particle caps and presentation values apply immediately; world-generation values apply to newly generated chunks only and are locked while a world is loaded; structural values (framebuffer size, heightmap-vs-vanilla generator, sine table, RNG-path compile-outs) stay build-time and are labelled as such. **Restore Defaults** returns the compiled defaults byte for byte; **Performance** enables Performance Mode with Target FPS uncapped, and **Performance+**, **Performance Extreme** and **Performance Limit** escalate from there (progressively smaller build/generation/lighting budgets, particle and entity caps, mesh-memory target and AI radii; Limit also pins view rung 1 and freezes animated textures), **Quality / Vanilla Parity** restores the vanilla generation counts, and any manual change becomes **Custom**. Values persist as `ps2Tuning*` keys in the same `options.txt`; corrupt or future-version values fall back to defaults. The stick deadzone stays in its existing canonical screen. The full classification of all `PS2_*` macros lives in `src/ps2/tuning/Ps2TuningInventory.md`.

While a text field is focused, the on-screen keyboard steps aside as soon as you type on the real keyboard (the pad can still submit with Start and close with Circle) and comes back on the first pad press. In chat the panel docks to the top of the screen so the input line and the newest chat lines stay visible.

Press **Select + Start** together to open the chat while playing (T on the keyboard does the same); Circle closes it like any other screen and Start sends the message. Select on its own still toggles the debug overlay (F3), and L1/R1 keep their hotbar cycling and menu scrolling roles everywhere — the chat combo touches no playing button.

### Nintendo Wii

The Wii build uses devkitPPC/libogc and a native GX rendering path. The Homebrew Channel layout remains:

```text
apps/OptiCraft/
```

### Nintendo 3DS

The 3DS build uses devkitARM with libctru and citro3d, with console-specific rendering, input, storage, and audio backends. Every build produces the `OptiCraft.3dsx` homebrew executable (with its `.smdh` cover) and an installable `OptiCraft.cia`, packaged straight from the `.elf` through the checked-in manifest `resources/3ds_cia.rsf`.

Runtime assets are read from the SD card instead of RomFS, so data can change without rebuilding or reinstalling the CIA. The expected runtime directory is:

```text
sd:/opticraft/
```

The `.cia` installs with FBI (or any CIA installer) and launches from the HOME menu on retail consoles, including Old 3DS/2DS models; the `.3dsx` runs from the Homebrew Launcher or in emulators such as Azahar.

#### 3DS controls

| Input | Menus / text entry | In game | Containers |
|---|---|---|---|
| Circle Pad | cursor and list navigation | movement | free cursor |
| C-Stick (New 3DS) | — | camera (deflect to look; same sensitivity setting as touch) | — |
| A | confirm; types the highlighted key on the on-screen keyboard | jump | pick up / place stack |
| B | back / cancel | place / use | close the container |
| X | space | attack / destroy | split stack / place one |
| Y | close the keyboard | inventory | close the keyboard |
| L | space | place / use | space |
| R | shift | attack / destroy | quick-move (shift-click) |
| ZL / ZR (New 3DS) | — | previous / next hotbar slot | — |
| D-Pad | menu navigation; keyboard cursor | left/right: hotbar slot, up: chat (multiplayer), down: perspective (F5) | move the selected slot |
| START | back; Enter while a text field is focused | pause | close the container |
| SELECT | space | sneak | space |
| Touch | pointer (the on-screen keyboard reads taps directly) | camera (drag to look) | pointer |

The shoulder buttons are deliberately swapped from the PC mouse convention: L places and R attacks. Text fields open the console's software keyboard first; if it is unavailable, the game draws an on-screen keyboard on the bottom screen. Confirming a keyboard session leaves the text in the field — for chat, pressing A then sends the message. In gameplay the touch panel moves the camera only; the triggers own both clicks, and the inventory is navigable end to end from the pad (D-pad to move the slot selection, A/B/R as above) the same way the other consoles do it.

**New 3DS extras** need no setup and no toggles: the C-Stick is a second camera stick in gameplay (its look rate follows how far it is pushed, and it shares the sensitivity setting with the touch camera), and ZL/ZR step the hotbar back/forward alongside the D-Pad's left/right, keeping the D-Pad free for the camera. Both are New 3DS/2DS hardware only — on Old models the inputs don't exist, the channels read as centred, and nothing changes.

Menus work from the pad alone on every screen, including the multiplayer server list: D-Pad or Circle Pad steps the selection through the server entries and the button rows (the list scrolls to keep the selection visible), A joins the highlighted server or presses the focused button, and B/START/Y go back. The touch panel keeps working alongside — while the finger is on the screen it owns the selection.

With the Legacy UI on, the inventory button opens the legacy crafting screen on every console, and its item strip is the inventory: D-pad **down** moves the pad cursor from the recipes into the 4x9 strip (up from the strip's top row goes back), and **A** on a strip slot grabs the stack — A on another slot swaps them, A on the same slot puts it back. Touch taps on the strip do the same. L/R stay on the category tabs and A on the recipes still crafts.

**Face-Button Camera** (toggle in OptiCraft Options) is an alternative control mode for gameplay: the A/B/X/Y diamond becomes a look pad (Y = left, A = right, X = up, B = down), attack and place live on the shoulders alone, and jump/sneak/inventory move to SELECT — tap SELECT or double-tap B to jump, hold SELECT to sneak, double-tap Y for the inventory. All three look inputs — face buttons, C-Stick and touch — share the sensitivity setting.

## Source layout

```text
src/
  3ds/          Nintendo 3DS implementation
  client/       Client-side shared code
  external/     Vendored sources compiled into the game (stb_image)
  java/         Java compatibility/runtime helpers
  locale/       Descriptive text helpers
  lwjgl/        LWJGL-style forwarding shims
  mods/         In-game mod loading framework and bundled mods
  net/          Game implementation
  pc/           Desktop-specific implementation
  platform/     Shared platform interfaces and backend selection
  ps2/          PlayStation 2 implementation
  util/         Shared utility code
  wii/          Nintendo Wii implementation

cmake/          Toolchains, source selection, and platform build logic
external/       Third-party dependencies
```

Platform targets deliberately select one implementation for each public backend. This keeps PC, PS2, Wii, and 3DS implementations from accidentally entering the same link target.

## Building

CMake 3.21 or newer is required. Presets are defined in `CMakePresets.json`.

Dependencies live under `external/` as **pinned git submodules**, so a working checkout needs the `--recurse-submodules` flag (or run `git submodule update --init --recursive` in an existing clone):

```sh
git clone --recurse-submodules <repo-url>
```

The pins: `GLFW` at `3.5.1`, `openal-soft` at `1.25.2`, `SDL3` at `release-3.4.18`, `zlib` at `v1.3.1`, `mbedtls` at `v3.6.7` (which itself carries a nested `framework` submodule — the recursive flag covers it), plus `stb` and `quirc` at their current upstream tips. The one non-submodule is `external/glad`: it is generated loader output with no upstream repository, so it stays vendored.

Game code uses bare includes such as `#include "Minecraft.h"`, resolved against `src/net/minecraft/src`. Console toolchain files add that include path themselves.

### Asset packs (`build_assets_gui.py`)

`build_assets_gui.py` (repo root) rebuilds `assets.pak`, `newfeatures.pak` and `proto.pak` from scratch: it downloads the official Minecraft 1.2.5 client jar and the pre-1.6 asset index from Mojang's public API (SHA-1 verified against the manifest), converts sounds to the console formats (`.adp` SPU2-ADPCM effects, `.pcm` music/streaming), layers the OptiCraft `diff/` overlay on top, and packs MCPK. No Mojang file is distributed in this repo — downloads land in `cache/` next to the script and are reused on later runs. If a local `diff/` is missing or incomplete, the missing files are fetched from the public assets repo with SHA-256 verification against its `MANIFEST.txt`; local files are never overwritten (disable with `--no-download-diff`). The script is in English and asks you to confirm that you own a legitimately licensed copy of Minecraft before downloading or building anything: in the console it prompts `[Y/n]` (Enter = yes), and in the window it shows the same Yes/No dialog; declining aborts without creating any file. OCH 112.0 always takes `assets/gui/gui.png` from the official client jar (the classic 1.2.5 buttons), ignoring any diff override.

**Requirements:** Python 3.9+ and `ffmpeg` (on PATH, or pass `--ffmpeg <path>`; `pip install imageio-ffmpeg` works as a fallback). Internet is needed on the first run.

#### Linux

```sh
sudo apt install python3 ffmpeg        # Debian/Ubuntu
# Arch:   sudo pacman -S python ffmpeg
# Fedora: sudo dnf install python3 ffmpeg

python3 build_assets_gui.py --cli --out ./salida
```

Optional GUI (needs `tkinter`: `sudo apt install python3-tk`, or the `tk` package on Arch/Fedora):

```sh
python3 build_assets_gui.py
```

#### Windows

```powershell
winget install Python.Python.3.12   # or download from python.org; tick "Add python.exe to PATH"
winget install Gyan.FFmpeg          # or download ffmpeg from ffmpeg.org and add its bin\ folder to PATH

py -3 build_assets_gui.py --cli --out .\salida
```

Optional GUI: double-click `build_assets.bat` (tkinter ships with the official Python installer).

The packs land in `./salida` (Linux) / `.\salida` (Windows) — copy them next to the executable (see the runtime layout under each target above). Useful flags: `--only assets.pak,newfeatures.pak,proto.pak`, `--ffmpeg <path>`, `--refresh`, `--no-download-diff`, `--diff <folder>`, `--cache <folder>`.

## Microsoft account login

The game can sign in with a Microsoft account through the standard device-code flow (the same chain every Java launcher speaks today: Microsoft OAuth -> Xbox Live -> XSTS -> Minecraft services), storing the tokens in `accounts.nbt` next to `servers.dat`. A signed-in account -- through the flow, or imported offline from a launcher file (below) -- overrides the offline `playerName` and registers the join with Mojang's session servers when connecting to online-mode servers. The **Player Settings** entry sits in the main menu (legacy column and Java-style menu alike) and in the corner of the multiplayer screen; it holds both halves of the identity: the offline name (used while no account is linked) and the Microsoft account (sign in, import, unlink).

- **Desktop**: the Mbed TLS transport (`external/mbedtls`) and the embedded Mozilla CA bundle ship in every build. The login UI shows by default: the build carries PrismLauncher's public client id (`c36a9fb6-4f2a-41ff-90bd-ae7cc92031eb`, GPL-3.0) because Microsoft no longer allowlists new third-party registrations for the Minecraft scopes; building with it means accepting the Microsoft Identity Platform Terms of Use. Override with `-DOPTICRAFT_MSA_CLIENT_ID=<id>` (empty hides the UI).
- **3DS**: the transport ships with networking (`3ds-curl`, certificate verification ON against `cacert.pem`, staged by `build 3ds.bat data`); same default client id, same override (`build 3ds.bat -DOPTICRAFT_MSA_CLIENT_ID=<id>`).
- **Wii/PS2**: no TLS stack in-tree; the sign-in flow cannot run there. An account imported from a launcher file (below) still works: the profile name applies and the join goes through the legacy session gateway over plain HTTP.

The client id ships defaulting to PrismLauncher's public id (above) because Microsoft no longer registers new third-party applications for the Minecraft scopes: a fresh Azure registration answers 403 Invalid app registration at Minecraft Services even with the OAuth+Xbox+XSTS chain succeeding. An empty id simply leaves the login UI hidden.

### Offline account import (launcher bridge)

The Player Settings screen can also import a sign-in another launcher already made, no network involved: PrismLauncher and MultiMC keep every account -- Minecraft access token and MSA refresh token included -- in an `accounts.json` file under their data directory. **Import account** reads that file, stores the account in `accounts.nbt` and uses it exactly like a local sign-in.

- **Which account**: the first usable Microsoft account in the file, in file order. Offline entries are skipped and the launcher's `active` flag is ignored -- it can point at an Offline profile while the MSA account sits right above it.
- **Where the file goes**: on consoles, copy `accounts.json` next to the game (the folder that holds `options.txt`, e.g. `MCBETA` on the PS2 USB drive). The PS2 build additionally probes the memory card (`mc0:/accounts.json`) and the game folder next to the ELF, so the copy is found even when saves and the install live on different devices; desktop builds also probe the standard launcher data directories directly (`%APPDATA%\PrismLauncher`, `%APPDATA%\MultiMC`, `$XDG_DATA_HOME` / `~/.local/share`, `~/Library/Application Support`). The **Import account** button is always shown: when no file is found it reports the path it looked for.
- **What is imported**: the Minecraft profile name/id, the Minecraft access token and (when present) the MSA refresh token plus the client id that issued it. The launcher already ran the ownership check, so the import itself never blocks on the network.
- **Token lifetime**: Minecraft access tokens last about a day. Desktop and 3DS refresh them automatically on the next join -- the imported refresh token is bound to the client id from the file (PrismLauncher's public id by default); PS2/Wii cannot refresh without TLS, so re-import `accounts.json` after the launcher renews it (opening any instance from PrismLauncher refreshes the account).
- **Online mode**: the join registers both the modern session-server hash and the legacy `session.minecraft.net` one, with the modern token in the `token:<token>:<uuid>` session format Java launchers hand Beta versions. The legacy registration is what a Beta server's own `checkserver.jsp` check reads, and the only one reachable from the consoles (plain HTTP).

### Desktop (Windows)

The `build gcc - *.bat` wrappers drive the presets below, picking a native Windows CMake automatically (never devkitPro's MSYS2 `cmake`, which writes POSIX paths into `build.ninja`). They also resolve the toolchain themselves: `gcc`/`g++` from the system MSYS2 (`C:\msys64\ucrt64\bin`, put on `PATH` for the session) and `ninja` passed explicitly via `-DCMAKE_MAKE_PROGRAM`, since the presets pin neither. The `gcc32-*` wrappers additionally need a 32-bit gcc (`C:\msys64\mingw32\bin`, `pacman -S mingw-w64-i686-gcc`) and fail with a clear message without one. All of them accept `clean` to wipe their build directory first.

```text
cmake --preset gcc-debug
cmake --build --preset gcc-debug
```

For a normal optimized build:

```text
cmake --preset gcc-release
cmake --build --preset gcc-release
```

### Desktop (Linux, macOS)

The `gcc-*` presets are MinGW/Windows-specific. On Linux and macOS use a plain CMake configure, which is also what CI does:

```sh
cmake -B build/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DMC_LOG_LEVEL=2 \
cmake --build build/release
```

On macOS, add `-DCMAKE_OSX_ARCHITECTURES=<arm64|x86_64>` to select the target architecture.

### 32-bit / legacy PC

The 32-bit desktop builds are driven by the `gcc32-*` presets (MinGW-w64 with `-m32 -msse2 -mfpmath=sse`):

```text
cmake --preset gcc32-release
cmake --build --preset gcc32-release
```

Use `gcc32-debug` for a debug build, and `gcc32-legacy-release` for the low-end profile targeting SSE2-class CPUs and legacy OpenGL hardware (reduced logging, `bin/Release` output layout). The wrappers `build gcc - release32.bat` and `build gcc - release32 - ultralowend.bat` drive the `gcc32-release` and `gcc32-legacy-release` presets respectively, picking a native Windows CMake automatically.

### PlayStation 2

```text
cmake --preset ps2-release
cmake --build --preset ps2-release
```

Use `ps2-debug` for a debug build. Asset staging remains a separate step so large runtime data is not recopied after every link:

```text
cmake --build --preset ps2-release --target ps2-data
```

The maintained wrapper `build ps2.bat` drives the same flow (`build ps2.bat data` stages the assets). The ps2dev toolchain is expected at `./psdevwindows/`; the preset exports `PS2DEV`/`PS2SDK` itself.

### Nintendo Wii

```text
cmake --preset wii-release
cmake --build --preset wii-release
```

Use `wii-debug` for a debug build and `wii-bringup` for the minimal hardware/toolchain bring-up target. The maintained wrapper `build wii.bat game` drives the release build; devkitPPC is found at `C:\devkitPro` or via `DEVKITPRO`.

### Nintendo 3DS

```text
cmake --preset 3ds-release
cmake --build --preset 3ds-release
```

Use `3ds-debug` for a debug build and `3ds-bringup` for the minimal toolchain bring-up smoke test. The maintained wrapper `build 3ds.bat` drives the release build and packages the installable `OptiCraft.cia` with `makerom`. devkitARM is found at `C:\devkitPro` or via `DEVKITPRO`.

## Development notes

OptiCraft Heritage contains substantial platform-specific changes compared with the behavior it reproduces. Examples include custom render backends, legacy UI work, low-memory chunk policies, console input layers, asset streaming, platform storage, audio backends, profiling, and console-specific performance tuning.

Some of that tuning is a clean-room port of techniques popularized by the community optimization-mod ecosystem (implemented from the observable technique, never from mod code): budgeted ray-cast occlusion culling for the entity and tile-entity render passes in the style of EntityCulling/moreculling (`src/platform/world/EntityOcclusionCache.*`), an unfocused-window render throttle with minimized-window audio muting in the style of Dynamic-FPS (`PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL`, `PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED`), fancy-leaves interior-face culling in the style of moreculling/Sodium (`PLATFORM_FANCY_LEAVES_FACE_CULLING`), and a display-list string cache for the desktop text path in the style of ImmediatelyFast (`FontRenderer`). Each is a per-platform tuning knob, so desktop can keep exact vanilla behavior where fidelity matters while the consoles take the performance trade.

When changing shared systems, keep the platform abstraction boundary intact and avoid introducing PC-only assumptions into common code. Likewise, console-specific optimizations should remain behind platform policies or dedicated backends whenever possible.

## Third-party software

Third-party libraries are kept under `external/` and retain their respective licenses and notices. Review those licenses independently before redistributing binaries.
