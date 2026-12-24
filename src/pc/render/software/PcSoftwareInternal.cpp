#include "pc/render/software/PcSoftwareInternal.h"

#if PLATFORM_PC

namespace
{
PcSoftwareState g_state;
}

PcSoftwareState& pcSoftwareState()
{
    return g_state;
}

void pcSoftwareMarkMvpDirty()
{
    g_state.mvpDirty = true;
}

const PcSoftwareMatrix& pcSoftwareGetMvp()
{
    if (g_state.mvpDirty)
    {
        g_state.cachedMvp = pcSoftwareMatrixMultiply(g_state.projection.top(), g_state.modelView.top());
        g_state.mvpDirty = false;
    }
    return g_state.cachedMvp;
}

#endif
