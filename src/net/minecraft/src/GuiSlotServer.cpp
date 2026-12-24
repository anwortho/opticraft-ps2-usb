#include "GuiSlotServer.h"

#include <memory>

#include "FontRenderer.h"
#include "GuiButton.h"
#include "GuiMultiplayer.h"
#include "GameSettings.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "ServerNBTStorage.h"
#include "UiStrings.h"
#include "java/System.h"
#include "platform/RenderAPI.h"
#include "ThreadPollServers.h"
#include "mods/serverutils/ServerUtilsMod.h"

namespace
{
// The map button sits immediately left of the ping bars (x + 205) and uses
// the 16x16 map item from gui/items.png (icon coord 12,3).
constexpr int_t INFO_ICON_X = 185;
constexpr int_t INFO_ICON_Y = -4;
constexpr int_t INFO_ICON_SIZE = 16;
constexpr int_t INFO_ICON_PADDING = 2;
constexpr int_t INFO_ICON_TEX_X = 12 * 16;
constexpr int_t INFO_ICON_TEX_Y = 3 * 16;
// The player-list button sits to the right of the player-count text on the
// second row. The count is right-aligned just left of it so both stay inside
// the row (which ends at x + 218). The paper item reads as a list.
constexpr int_t PLAYER_ICON_X = 202;
constexpr int_t PLAYER_ICON_Y = 10;
constexpr int_t PLAYER_ICON_SIZE = 16;
constexpr int_t PLAYER_ICON_PADDING = 2;
constexpr int_t PLAYER_ICON_TEX_X = 10 * 16;
constexpr int_t PLAYER_ICON_TEX_Y = 3 * 16;
constexpr int_t PLAYER_COUNT_RIGHT = PLAYER_ICON_X - 3;
// Original right alignment the count used before the player-list button
// existed. Restored when Server Utils is disabled so the row looks exactly
// like it used to.
constexpr int_t PLAYER_COUNT_RIGHT_NO_BUTTONS = 215;
} // namespace

GuiSlotServer::GuiSlotServer(GuiMultiplayer *parent)
    : GuiSlot(parent->getMinecraft(), parent->width, parent->height, 32, parent->height - 64, 36),
      parentGui(parent)
{
}

int_t GuiSlotServer::getSize()
{
    return parentGui != nullptr ? (int_t)parentGui->getServerList().size() : 0;
}

void GuiSlotServer::elementClicked(int_t index, bool doubleClicked)
{
    if (parentGui == nullptr)
        return;
    parentGui->setSelectedServer(index);
    const bool valid = index >= 0 && index < getSize();
    if (doubleClicked && valid)
        parentGui->joinServer(index);
}

bool GuiSlotServer::isSelected(int_t index)
{
    return parentGui != nullptr && index == parentGui->getSelectedServer();
}

int_t GuiSlotServer::getContentHeight()
{
    return getSize() * 36;
}

bool GuiSlotServer::shouldDrawBackgroundTexture() const
{
    Minecraft *minecraft = parentGui != nullptr ? parentGui->getMinecraft() : nullptr;
    return minecraft == nullptr || minecraft->gameSettings == nullptr || !minecraft->gameSettings->legacyUI;
}

void GuiSlotServer::drawBackground()
{
    Minecraft *minecraft = parentGui != nullptr ? parentGui->getMinecraft() : nullptr;
    if (parentGui != nullptr && (minecraft == nullptr || minecraft->gameSettings == nullptr || !minecraft->gameSettings->legacyUI))
        parentGui->drawDefaultBackground();
}

void GuiSlotServer::drawSlot(int_t index, int_t x, int_t y, int_t, Tessellator *)
{
    if (parentGui == nullptr || index < 0 || index >= getSize())
        return;

    const std::shared_ptr<ServerNBTStorage> server = parentGui->getServerList()[(std::size_t)index];
    if (server == nullptr)
        return;

    std::string name;
    std::string host;
    std::string motd;
    std::string playerCount;
    int_t displayProto = ProtocolVersions::kAutoVersion;
    long_t lag = -2;
    bool polled = false;
    bool shouldPoll = false;
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        name = server->name;
        host = server->host;
        motd = server->motd;
        playerCount = server->playerCount;
        displayProto = (server->version != ProtocolVersions::kAutoVersion)
                           ? server->version
                           : server->detectedVersion;
        lag = server->lag;
        polled = server->polled;
#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
        // The console poll schedule: one poll in flight. Both machines
        // funnel every socket command through one narrow pipe (the IOP RPC
        // bridge there, the single soc:U session here), so concurrent rows
        // only contend for it -- and a dead row's bounded wait is what
        // keeps every later row's DNS and handshake moving. The 3DS also
        // re-arms failed rows on a 5-second ladder (its detached worker
        // absorbs the wait); the PS2 polls inline, so a row is attempted
        // once per list and only Refresh builds a new one. PC and the Wii
        // interleave freely and keep the wider budget.
        constexpr int_t maxPollThreads = 1;
        const long_t now = System::currentTimeMillis();
        const bool retryDue = server->polled && server->lag == -1 &&
                              server->nextPollTime > 0 && now >= server->nextPollTime;
#else
        constexpr int_t maxPollThreads = 5;
        constexpr bool retryDue = false;
#endif
        if ((!server->polled || retryDue) && GuiMultiplayer::getThreadsPending() < maxPollThreads)
        {
            server->polled = true;
            server->lag = -2;
#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
            server->nextPollTime = 0;
#endif
            server->motd.clear();
            server->playerCount.clear();
            server->playerNames.clear();
            ++server->playerNamesRevision;
            polled = true;
            lag = -2;
            motd.clear();
            playerCount.clear();
            shouldPoll = true;
        }
    }

    if (shouldPoll)
    {
        GuiMultiplayer::incrementThreadsPending();
        ThreadPollServers::start(server);
    }

    // Server Utils owns the two row buttons. When it is disabled the rows
    // show only the normal MOTD, player count and ping bars.
    const bool serverUtils = ServerUtilsMod::isActive();
    const int_t playerCountRight =
        serverUtils ? PLAYER_COUNT_RIGHT : PLAYER_COUNT_RIGHT_NO_BUTTONS;

    FontRenderer *font = parentGui->getFontRenderer();
    const std::string badge = "[" + ProtocolVersions::displayBadge(displayProto) + "]";
    const int_t badgeWidth = font->getStringWidth(badge);
    const std::string trimmedName = font->trimStringToWidth(name, 198 - badgeWidth);
    parentGui->drawString(font, trimmedName, x + 2, y + 1, 0xffffff);
    parentGui->drawString(font, badge, x + 201 - badgeWidth, y + 1,
                          protocol::isBedrockProtocol(static_cast<int>(displayProto)) ? 0x55ffff : 0xa0d8ff);
    const std::string visibleMotd = font->trimStringToWidth(motd, INFO_ICON_X - 12);
    parentGui->drawString(font, visibleMotd, x + 2, y + 12, 0x808080);
    parentGui->drawString(font, playerCount, x + playerCountRight - font->getStringWidth(playerCount), y + 12, 0x808080);
    parentGui->drawString(font, host, x + 2, y + 23, 0x303030);

    Minecraft *minecraft = parentGui->getMinecraft();
    if (minecraft == nullptr || minecraft->renderEngine == nullptr)
        return;

    const int_t infoX = x + INFO_ICON_X;
    const int_t infoY = y + INFO_ICON_Y;
    const bool infoHovered =
        serverUtils &&
        currentMouseX >= infoX - INFO_ICON_PADDING &&
        currentMouseY >= infoY - INFO_ICON_PADDING &&
        currentMouseX < infoX + INFO_ICON_SIZE + INFO_ICON_PADDING &&
        currentMouseY < infoY + INFO_ICON_SIZE + INFO_ICON_PADDING;

    const int_t playerIconX = x + PLAYER_ICON_X;
    const int_t playerIconY = y + PLAYER_ICON_Y;
    const bool playerHovered =
        serverUtils &&
        currentMouseX >= playerIconX - PLAYER_ICON_PADDING &&
        currentMouseY >= playerIconY - PLAYER_ICON_PADDING &&
        currentMouseX < playerIconX + PLAYER_ICON_SIZE + PLAYER_ICON_PADDING &&
        currentMouseY < playerIconY + PLAYER_ICON_SIZE + PLAYER_ICON_PADDING;

    // Both row buttons use item textures from items.png; the ping bars below
    // come from icons.png, so the texture is switched back afterwards. They
    // deliberately draw no hover background: only the icon itself is visible,
    // so the buttons blend into the row like the ping bars do.
    if (serverUtils)
    {
        minecraft->renderEngine->bindTexture(minecraft->renderEngine->getTexture("/gui/items.png"));
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        parentGui->drawTexturedModalRect(infoX, infoY, INFO_ICON_TEX_X, INFO_ICON_TEX_Y,
                                         INFO_ICON_SIZE, INFO_ICON_SIZE);
        parentGui->drawTexturedModalRect(playerIconX, playerIconY, PLAYER_ICON_TEX_X, PLAYER_ICON_TEX_Y,
                                         PLAYER_ICON_SIZE, PLAYER_ICON_SIZE);
    }

    minecraft->renderEngine->bindTexture(minecraft->renderEngine->getTexture("/gui/icons.png"));

    int_t iconColumn = 0;
    int_t iconRow = 0;
    std::string tooltip;
    if (polled && lag != -2)
    {
        if (lag < 0) iconRow = 5;
        else if (lag < 150) iconRow = 0;
        else if (lag < 300) iconRow = 1;
        else if (lag < 600) iconRow = 2;
        else if (lag < 1000) iconRow = 3;
        else iconRow = 4;
        tooltip = lag < 0 ? "(no connection)" : std::to_string(lag) + "ms";
    }
    else
    {
        iconColumn = 1;
        iconRow = (int_t)((System::currentTimeMillis() / 100 + index * 2) & 7);
        if (iconRow > 4) iconRow = 8 - iconRow;
        tooltip = "Polling..";
    }

    parentGui->drawTexturedModalRect(x + 205, y, iconColumn * 10, 176 + iconRow * 8, 10, 8);
    constexpr int_t padding = 4;
    const bool pingHovered =
        currentMouseX >= x + 205 - padding && currentMouseY >= y - padding &&
        currentMouseX <= x + 215 + padding && currentMouseY <= y + 8 + padding;
    if (infoHovered)
        parentGui->setTooltipText(uiText("Server information"));
    else if (playerHovered)
        parentGui->setTooltipText(uiText("Player list"));
    else if (pingHovered)
        parentGui->setTooltipText(tooltip);
}

bool GuiSlotServer::rowWidgetClicked(int_t index, int_t mouseX, int_t mouseY,
                                     int_t rowX, int_t rowY)
{
    if (parentGui == nullptr)
        return false;

    if (!ServerUtilsMod::isActive())
        return false;

    const int_t infoX = rowX + INFO_ICON_X;
    const int_t infoY = rowY + INFO_ICON_Y;
    if (mouseX >= infoX - INFO_ICON_PADDING && mouseX < infoX + INFO_ICON_SIZE + INFO_ICON_PADDING &&
        mouseY >= infoY - INFO_ICON_PADDING && mouseY < infoY + INFO_ICON_SIZE + INFO_ICON_PADDING)
    {
        parentGui->openServerInfo(index);
        return true;
    }

    const int_t playerX = rowX + PLAYER_ICON_X;
    const int_t playerY = rowY + PLAYER_ICON_Y;
    if (mouseX >= playerX - PLAYER_ICON_PADDING && mouseX < playerX + PLAYER_ICON_SIZE + PLAYER_ICON_PADDING &&
        mouseY >= playerY - PLAYER_ICON_PADDING && mouseY < playerY + PLAYER_ICON_SIZE + PLAYER_ICON_PADDING)
    {
        parentGui->openPlayerList(index);
        return true;
    }

    return false;
}
