#pragma once

#include <memory>

#include "GuiScreen.h"

class GuiButton;
class ServerNBTStorage;

// net.minecraft.src.GuiServerInfo
//
// Read-only card opened from the map button in a server-list row. It shows
// the entry's name and address, the latest poll result and the short
// activity trail kept by ThreadPollServers for this session.
class GuiServerInfo : public GuiScreen
{
public:
    GuiServerInfo(GuiScreen *parent, const std::shared_ptr<ServerNBTStorage> &server);

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
    void actionPerformed(GuiButton *button) override;
    void keyTyped(char_t c, int_t key) override;

private:
    GuiScreen *parentScreen;
    std::shared_ptr<ServerNBTStorage> server;
};
