// Ps2Heap.h -- allocation-failure diagnostics for the Emotion Engine.
//
// The PS2 counterpart of src/wii/WiiHeap.h, and deliberately the same shape:
// platform/Diagnostics.h is the seam both consoles are reached through, and
// GuiErrorScreen renders exactly five short lines from it. Before this file
// that seam returned empty strings on PS2, so the out-of-memory screen came up
// blank on the console with the smallest heap of the two.
//
// What this does NOT catch
// ------------------------
// Only allocation FAILURE. A heap whose structures have been corrupted -- by
// anything writing past the end of a buffer, gsKit's unchecked draw queue being
// the documented offender here -- does not fail: malloc walks a broken free
// list and never returns. That looks like a hang, not an OOM, and no amount of
// bad_alloc reporting will describe it. ps2_gs_queue_check_overflow() in
// Ps2GsQueue.cpp exists for that half of the problem.
#pragma once

#ifdef PS2_PLATFORM

// Fill the diagnostic lines from the last throwing allocation plus the current
// heap state. Called from platformCaptureBadAlloc() when bad_alloc is caught,
// while the heap is already under pressure -- so it allocates nothing.
void ps2HeapCaptureBadAlloc();

// One captured line, index 0..4. Never null; an uncaptured slot is "".
const char* ps2HeapLastBadAllocLine(unsigned index);

// Diagnostic tag for "which code was asking for memory". Wrap a risky
// allocation in a Ps2AllocSiteScope and, if operator new fails inside it, the
// out-of-memory screen names the site. Not thread-safe on purpose: it is only a
// label for the diagnostic, never used for decisions.
const char* ps2HeapAllocSite();
void ps2HeapSetAllocSite(const char* site);

struct Ps2AllocSiteScope
{
    const char* previous;
    explicit Ps2AllocSiteScope(const char* site) : previous(ps2HeapAllocSite())
    {
        ps2HeapSetAllocSite(site);
    }
    ~Ps2AllocSiteScope() { ps2HeapSetAllocSite(previous); }
    Ps2AllocSiteScope(const Ps2AllocSiteScope&) = delete;
    Ps2AllocSiteScope& operator=(const Ps2AllocSiteScope&) = delete;
};

#endif // PS2_PLATFORM
