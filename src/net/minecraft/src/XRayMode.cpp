#include "XRayMode.h"

#include "Minecraft.h"
#include "NewFeatures.h"
#include "RenderGlobal.h"

namespace
{
bool s_active = false;
bool s_comboEnabled = false;
}

namespace XRayMode
{
bool active()
{
    return s_active;
}

bool isVisibleBlock(int blockID)
{
    return NewFeatures::isXrayBlock(blockID);
}

void setActive(bool active)
{
    if (s_active == active)
        return;

    s_active = active;

    // Keep the renderer grid and invalidate its compiled meshes. The normal
    // incremental build then re-emits only the blocks this mode allows.
    Minecraft *mc = Minecraft::getMinecraft();
    if (mc != nullptr && mc->renderGlobal != nullptr)
        mc->renderGlobal->markAllRenderersDirty();
}

void toggle()
{
    setActive(!s_active);
}

void reset()
{
    // World changes discard the old renderer, so there is nothing to rebuild.
    s_active = false;
}

bool comboEnabled()
{
    return s_comboEnabled;
}

void setComboEnabled(bool enabled)
{
    s_comboEnabled = enabled;
}
}
