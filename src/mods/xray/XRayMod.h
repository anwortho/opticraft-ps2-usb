#pragma once

#include "mods/IMod.h"

class Minecraft;
class World;

// Compiled X-Ray mod. The renderer hides every block except ores and ancient
// debris while XRayMode is active; the combo only toggles that state.
class XRayMod : public IMod
{
public:
    XRayMod();

    std::string getId() const override { return "xray_compiled"; }
    std::string getName() const override { return "X-Ray"; }
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override
    {
        return "Shows ores and ancient debris through terrain. Toggle: L1+R1+L2+R2 (PS2) / F6 (PC)";
    }
    std::string getAuthor() const override { return "OptiCraft"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool enabled) override;

    void onInit(Minecraft *mc) override;
    void onTick() override;

private:
    Minecraft *m_mc;
    World *m_lastWorld;
    bool m_enabled;
    bool m_comboWasPressed;
};
