#pragma once

#include "LegacyOptionsScreen.h"

class GuiButton;
class Ps2TuningKnobSlider;
class Ps2TuningPresetSlider;

// PS2-only live tuning menu. Reachable from LegacyVideoOptions and from
// GuiVideoSettings (Java UI, PS2 category). All navigation reuses
// LegacyOptionsScreen's pad state machine (D-pad/stick move, left/right
// adjust, Cross confirm, Circle back) plus L1/R1 category jumps and
// hold-to-repeat. The .cpp is empty on non-PS2 platforms; call sites are
// PLATFORM_PS2-guarded.
class GuiPs2TuningSettings : public LegacyOptionsScreen
{
public:
    GuiPs2TuningSettings(GuiScreen *parent, GameSettings *settingsValue,
        LegacyOptionsBackgroundMode backgroundModeValue = LegacyOptionsBackgroundMode::Panorama);

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void updateScreen() override;

protected:
    void actionPerformed(GuiButton *button) override;
    void returnToParent() override;

private:
    friend class Ps2TuningKnobSlider;
    friend class Ps2TuningPresetSlider;
    void applyPreset(int_t index);
    int_t derivePresetIndex() const;
    void rebuildCategory();
    void positionKnobRows();
    void ensureSelectedVisible();
    void switchCategory(int_t direction);
    void markDirty();
    void setStatus(const std::string &text);

    int_t categoryIndex;
    int_t presetIndex;
    int_t scrollOffset;
    std::string statusText;
    bool dirty;
    bool pendingRebuild;
    bool entryLatch;
    long long lastSaveUs;
    long long repeatStartUs[4];
    long long repeatLastUs[4];
};
