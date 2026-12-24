#pragma once

// Diagnostic-only fireball trace. Disabled in normal builds; a diagnostic
// build compiles with -DFIREBALL_TRACE=1 and writes to fireball.log lazily,
// only when a ghast/fireball event happens. Nothing is opened during boot.
#ifndef FIREBALL_TRACE
#define FIREBALL_TRACE 0
#endif

#if FIREBALL_TRACE
void fireballTrace(const char *format, ...);
#else
inline void fireballTrace(const char *, ...) {}
#endif
