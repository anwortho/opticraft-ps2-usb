#pragma once

#ifdef PS2_PLATFORM

#include "net/minecraft/src/GuiScreen.h"

#include <string>

class GuiPs2Playlist : public GuiScreen
{
public:
    explicit GuiPs2Playlist(int playerIndex = 0);
    ~GuiPs2Playlist() override = default;

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void updateScreen() override;
    void onGuiClosed() override;
    void handleSpecializedMenuInput() override;
    bool usesSpecializedMenuNavigation() const override { return true; }

protected:
    void keyTyped(char_t c, int_t key) override;

private:
    void closeScreen();
    void playSelected();
    void stopPlayback();
    void refreshTracks();
    void setStatus(const std::string &text);
    void clampSelection();

    int m_playerIndex;
    int m_selectedIndex;
    int m_scrollOffset;
    int m_maxVisibleRows;
    int m_statusTicks;
    unsigned short m_prevHeld;
    std::string m_status;
};

#endif // PS2_PLATFORM
