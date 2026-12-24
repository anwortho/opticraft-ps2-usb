#pragma once

#include "platform/PlatformConfig.h"

// -----------------------------------------------------------------------------
// Client lifecycle policies
// -----------------------------------------------------------------------------
// These describe behavior, not hardware APIs. Minecraft.cpp should consume these
// neutral names rather than branching on Wii/PS2 directly.
#if PLATFORM_PS2
#  define PLATFORM_LOAD_TERRAIN_MIN_MS             PS2_LOAD_TERRAIN_MIN_MS
#  define PLATFORM_LOAD_TERRAIN_WARMUP_MS          PS2_LOAD_TERRAIN_WARMUP_MS
#  define PLATFORM_PRELOAD_LIGHTING_STEPS          4
#  define PLATFORM_UNLOAD_AFTER_PRELOAD             0
#  define PLATFORM_DEFER_PORTAL_TRANSITION          0
#  define PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL  1
#  define PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED         0
#elif PLATFORM_WII
#  define PLATFORM_LOAD_TERRAIN_MIN_MS             PLATFORM_WII_LOAD_MIN_MS
#  define PLATFORM_LOAD_TERRAIN_WARMUP_MS          PLATFORM_WII_LOAD_WARMUP_MS
#  define PLATFORM_PRELOAD_LIGHTING_STEPS          0
#  define PLATFORM_UNLOAD_AFTER_PRELOAD             0
#  define PLATFORM_DEFER_PORTAL_TRANSITION          1
#  define PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL  1
#  define PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED         0
#elif PLATFORM_3DS
#  define PLATFORM_LOAD_TERRAIN_MIN_MS             0
#  define PLATFORM_LOAD_TERRAIN_WARMUP_MS          0
#  define PLATFORM_PRELOAD_LIGHTING_STEPS          0
#  define PLATFORM_UNLOAD_AFTER_PRELOAD             0
#  define PLATFORM_DEFER_PORTAL_TRANSITION          1
#  define PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL  1
#  define PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED         0
#elif PLATFORM_PSP
#  define PLATFORM_LOAD_TERRAIN_MIN_MS             0
#  define PLATFORM_LOAD_TERRAIN_WARMUP_MS          0
#  define PLATFORM_PRELOAD_LIGHTING_STEPS          0
#  define PLATFORM_UNLOAD_AFTER_PRELOAD             0
#  define PLATFORM_DEFER_PORTAL_TRANSITION          0
#  define PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL  1
#  define PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED         0
#else
#  define PLATFORM_LOAD_TERRAIN_MIN_MS             0
#  define PLATFORM_LOAD_TERRAIN_WARMUP_MS          0
#  define PLATFORM_PRELOAD_LIGHTING_STEPS          0
#  define PLATFORM_UNLOAD_AFTER_PRELOAD             1
#  define PLATFORM_DEFER_PORTAL_TRANSITION          0
// Dynamic-FPS-style unfocused render throttle (see Minecraft.cpp's render
// gate). Only meaningful on desktop: the console Display backends report
// isActive() == true forever, so 1 (render every frame) keeps their loop
// exactly as it was.
#  define PLATFORM_UNFOCUSED_RENDER_FRAME_INTERVAL  10
// Dynamic-FPS-style audio mute while minimized (see SoundManager_PC's
// listener gate): a taskbar-docked window is not being listened to either.
#  define PLATFORM_MUTE_AUDIO_WHEN_MINIMIZED         1
#endif

#if PLATFORM_PS2
#  define PLATFORM_CLIENT_TIMER_HACK_THREAD          0
#  define PLATFORM_CLIENT_PAID_CHECK                 0
#  define PLATFORM_SYNC_STATS_ON_GUI_CHANGE          0
#  define PLATFORM_EXIT_PROCESS_ON_SHUTDOWN          0
#  define PLATFORM_RETURN_TO_MENU_ON_OOM             0
#  define PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL   0
#elif PLATFORM_WII
#  define PLATFORM_CLIENT_TIMER_HACK_THREAD          0
#  define PLATFORM_CLIENT_PAID_CHECK                 0
#  define PLATFORM_SYNC_STATS_ON_GUI_CHANGE          0
#  define PLATFORM_EXIT_PROCESS_ON_SHUTDOWN          1
#  if WII_OOM_ERROR_SCREEN
#    define PLATFORM_RETURN_TO_MENU_ON_OOM           0
#  else
#    define PLATFORM_RETURN_TO_MENU_ON_OOM           1
#  endif
#  define PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL   1
#elif PLATFORM_PSP
#  define PLATFORM_CLIENT_TIMER_HACK_THREAD          0
#  define PLATFORM_CLIENT_PAID_CHECK                 0
#  define PLATFORM_SYNC_STATS_ON_GUI_CHANGE          0
#  define PLATFORM_EXIT_PROCESS_ON_SHUTDOWN          0
#  define PLATFORM_RETURN_TO_MENU_ON_OOM             0
#  define PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL   0
#elif PLATFORM_3DS
// Mirrors the Wii minus its OOM error screen: the 3DS returns to the title
// menu instead of exiting to the HOME menu on OOM (there is no 3DS equivalent
// of WII_OOM_ERROR_SCREEN yet), and the main thread owns shutdown so
// aptMainLoop() can drive the teardown. No timer-hack thread, no sync, no
// paid check -- see the Wii block above for why each one is 0 on a console.
#  define PLATFORM_CLIENT_TIMER_HACK_THREAD          0
#  define PLATFORM_CLIENT_PAID_CHECK                 0
#  define PLATFORM_SYNC_STATS_ON_GUI_CHANGE          0
#  define PLATFORM_EXIT_PROCESS_ON_SHUTDOWN          1
#  define PLATFORM_RETURN_TO_MENU_ON_OOM             1
#  define PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL   1
#else
#  define PLATFORM_CLIENT_TIMER_HACK_THREAD          1
#  ifdef NO_NETWORK
#    define PLATFORM_CLIENT_PAID_CHECK               0
#  else
#    define PLATFORM_CLIENT_PAID_CHECK               1
#  endif
#  define PLATFORM_SYNC_STATS_ON_GUI_CHANGE          1
#  define PLATFORM_EXIT_PROCESS_ON_SHUTDOWN          1
#  define PLATFORM_RETURN_TO_MENU_ON_OOM             0
#  define PLATFORM_RELEASE_OLD_WORLD_BEFORE_PORTAL   0
#endif

// Online skin download by Minecraft username (HTTP via minotar.net on port 80).
// Enabled on PS2 and desktop by default; can be enabled on any other console platform.
#if PLATFORM_PS2 || !defined(PLATFORM_CONSOLE)
#  define PLATFORM_HAS_ONLINE_SKIN_DOWNLOAD 1
#else
#  define PLATFORM_HAS_ONLINE_SKIN_DOWNLOAD 0
#endif

