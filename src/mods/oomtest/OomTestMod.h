#pragma once

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)

#include "mods/IMod.h"

// Console debug mod: deliberately drives the game into its OutOfMemory
// handler so the dedicated GuiErrorScreen can be inspected on real hardware.
// It does not exhaust the heap; it asks operator new for a request far larger
// than the console heap, which fails immediately through the same path as a
// real allocation failure.
class OomTestMod : public IMod
{
public:
    OomTestMod();
    ~OomTestMod() override = default;

    std::string getId() const override { return "oomtest"; }
    std::string getName() const override
    {
#if defined(PS2_PLATFORM)
        return "OOM Test (PS2)";
#else
        return "OOM Test (Wii)";
#endif
    }
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override
    {
#if PLATFORM_PS2
        return "Forces the OOM error screen with L1+R1+SELECT held 0.75 s (test only).";
#else
        return "Forces the OOM error screen: GC L+R+Z, Classic L+R+Minus, Wiimote 1+2+Minus (test only).";
#endif
    }
    std::string getAuthor() const override { return "OptiCraft"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool state) override { m_enabled = state; }

    void onInit(Minecraft *mc) override;
    void onTick() override;

private:
    void triggerOom();

    Minecraft *m_mc;
    bool m_enabled;
    bool m_comboWasHeld;
    long_t m_comboStartMs;
};

#endif // PS2_PLATFORM || WII_PLATFORM
