#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "GuiScreen.h"
#include "java/String.h"

class GuiButton;
class ServerNBTStorage;

// net.minecraft.src.GuiPlayerList
//
// Scrollable view of the online names a server published in its status
// response (players.sample). Opened from the player button in a server-list
// row. The list is a GuiSlot, so it keeps the usual scrollbar, while the
// Previous/Next buttons move exactly one viewport at a time.
class GuiPlayerList : public GuiScreen
{
public:
    GuiPlayerList(GuiScreen *parent, const std::shared_ptr<ServerNBTStorage> &server);
    ~GuiPlayerList() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
    void actionPerformed(GuiButton *button) override;
    void keyTyped(char_t c, int_t key) override;

private:
    class GuiSlotPlayer;

    void refreshPlayers();
    void updateNavigationButtons();
    void scrollPage(int_t direction);

    GuiScreen *parentScreen;
    std::shared_ptr<ServerNBTStorage> server;
    GuiSlotPlayer *playerSlot;
    GuiButton *buttonPrevious;
    GuiButton *buttonNext;
    std::string serverName;
    std::vector<jstring> playerNames;
    std::uint64_t playerNamesRevision = 0;
};
