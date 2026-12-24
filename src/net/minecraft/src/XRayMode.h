#pragma once

// Render-side X-Ray state. The compiled X-Ray mod toggles it; the terrain
// renderers read it to hide every block except ores and ancient debris.
namespace XRayMode
{
bool active();
void setActive(bool active);
void toggle();
void reset();
bool isVisibleBlock(int blockID);

// The PS2 mapper only reserves the shoulder chord while the compiled X-Ray
// mod is enabled.
bool comboEnabled();
void setComboEnabled(bool enabled);
}
