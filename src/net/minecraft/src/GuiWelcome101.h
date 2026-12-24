#pragma once

#include "GuiScreen.h"
#include "NewMainMenuLayout.h"

class Minecraft;

// One-shot OCH 105.0 welcome modal. Both buttons dismiss it; dismissal is
// persisted both in options.txt and in a marker file so it cannot come back
// after a normal restart.
class GuiWelcome101 : public GuiScreen
{
public:
    explicit GuiWelcome101(GuiScreen *parent);

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    bool doesGuiPauseGame() override;

    // Returns true exactly once per session when the welcome has not been
    // acknowledged yet. Calling it consumes the session offer.
    static bool tryOffer(Minecraft *minecraft);
    static bool hasBeenAcknowledged(Minecraft *minecraft);

protected:
    bool usesSpecializedMenuNavigation() const override { return true; }
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;

private:
    void computePanel(int_t screenWidth, int_t screenHeight);
    void dismiss();
    void drawWrappedText(const std::string &text, int_t x, int_t y,
                         int_t maxWidth, int_t lineHeight, int_t color);
    void drawFeatureImage(const char *path, const NewMainMenuRect &box);

    GuiScreen *parentScreen;
    int_t m_focus; // 0 = Continue, 1 = Hum...?
    NewMainMenuRect m_panel;
    NewMainMenuRect m_continueButton;
    NewMainMenuRect m_humButton;
    int_t m_buttonHeight;
};
