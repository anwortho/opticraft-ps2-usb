#pragma once

#include "platform/PlatformConfig.h"

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || defined(PSP_PLATFORM) || PLATFORM_PSP || PLATFORM_PC

#if defined(PS2_PLATFORM) || defined(PSP_PLATFORM) || PLATFORM_PSP
#include "platform/time.h"
#elif defined(WII_PLATFORM)
#include <ogc/lwp_watchdog.h>
#elif defined(CTR_PLATFORM)
#include <3ds.h>
#else
#include <chrono>
#endif

// Millisecond clock for the console input helpers -- the on-screen keyboard and
// controller menu repeat.
//
// Not System::currentTimeMillis(): that rides std::chrono::system_clock, which
// on the PS2 is only as alive as the BIOS timer behind it -- the same source
// that leaves System::nanoTime() sitting still on some revisions. These are
// the clocks each console's own code already paces itself with. The desktop
// uses steady_clock for the same reason (monotonic auto-repeat timing).
inline int consoleInputNowMs()
{
#if defined(PS2_PLATFORM) || defined(PSP_PLATFORM) || PLATFORM_PSP
	return (int)(getTimeS() * 1000.0f);
#elif defined(WII_PLATFORM)
	return (int)ticks_to_millisecs(gettime());
#elif defined(CTR_PLATFORM)
	// The 268 MHz system tick, not osGetTime(): this clock only needs
	// millisecond resolution for auto-repeat, and the tick counter stays at
	// 268 MHz even with the New 3DS core boosted to 804 MHz (libctru's
	// SYSCLOCK_ARM11 is documented as the rate "in CTR mode and in
	// svcGetSystemTick"), so one code path serves both models.
	//
	// Masked to 30 bits so the result stays a positive int and the
	// "now + repeat delay" additions below cannot overflow INT_MAX; the mask
	// wraps about every 12.4 days, costing at most one missed auto-repeat.
	return (int)((svcGetSystemTick() / (u64)CPU_TICKS_PER_MSEC) & 0x3FFFFFFF);
#else
	// Desktop: steady_clock is monotonic, unlike currentTimeMillis(). Same
	// 30-bit mask as the 3DS path so the addition arithmetic cannot overflow.
	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
	return (int)(ms & 0x3FFFFFFF);
#endif
}

#endif // PS2_PLATFORM || WII_PLATFORM || CTR_PLATFORM || PSP_PLATFORM || PC
