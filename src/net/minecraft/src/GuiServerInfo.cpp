#include "GuiServerInfo.h"

#include <algorithm>
#include <string>

#include "FontRenderer.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "ServerNBTStorage.h"
#include "UiStrings.h"
#include "java/System.h"
#include "pc/lwjgl/Keyboard.h"

namespace
{
constexpr int_t BUTTON_DONE = 0;
constexpr int_t PANEL_MAX_WIDTH = 300;
constexpr int_t PANEL_MAX_HEIGHT = 184;
constexpr int_t MAX_ACTIVITY_ROWS = 5;
constexpr int_t ACTIVITY_ROW_HEIGHT = 12;

struct Layout
{
    int_t panelX;
    int_t panelY;
    int_t panelW;
    int_t panelH;
};

Layout computeLayout(int_t width, int_t height)
{
    Layout layout;
    layout.panelW = std::min(PANEL_MAX_WIDTH, width - 40);
    if (layout.panelW < 160)
        layout.panelW = width - 8;
    layout.panelH = std::min(PANEL_MAX_HEIGHT, height - 52);
    if (layout.panelH < 120)
        layout.panelH = height - 44;
    layout.panelX = (width - layout.panelW) / 2;
    layout.panelY = (height - layout.panelH) / 2 - 6;
    if (layout.panelY < 4)
        layout.panelY = 4;
    return layout;
}

std::string relativeAge(long_t now, long_t timestamp)
{
    long_t seconds = (now - timestamp) / 1000;
    if (seconds < 0)
        seconds = 0;
    if (seconds < 5)
        return uiText("just now");
    if (seconds < 60)
        return std::to_string(seconds) + "s " + uiText("ago");
    const long_t minutes = seconds / 60;
    if (minutes < 60)
        return std::to_string(minutes) + "m " + uiText("ago");
    const long_t hours = minutes / 60;
    if (hours < 24)
        return std::to_string(hours) + "h " + uiText("ago");
    return std::to_string(hours / 24) + "d " + uiText("ago");
}

std::string statusText(bool polled, long_t lag)
{
    if (!polled)
        return uiText("Waiting for check...");
    if (lag == -2)
        return uiText("Checking...");
    if (lag < 0)
        return uiText("Offline");
    return uiText("Online");
}

int_t statusColor(bool polled, long_t lag)
{
    if (!polled || lag == -2)
        return 0xa0a0a0;
    if (lag < 0)
        return 0xff5555;
    return 0x55ff55;
}

std::string pingText(bool polled, long_t lag)
{
    if (!polled)
        return uiText("Not checked yet");
    if (lag == -2)
        return uiText("Checking...");
    if (lag < 0)
        return uiText("No connection");
    return std::to_string(lag) + " ms";
}
} // namespace

GuiServerInfo::GuiServerInfo(GuiScreen *parent, const std::shared_ptr<ServerNBTStorage> &serverEntry)
    : parentScreen(parent), server(serverEntry)
{
}

void GuiServerInfo::initGui()
{
    clearControlList();
    const Layout layout = computeLayout(width, height);
    int_t buttonY = layout.panelY + layout.panelH + 4;
    if (buttonY + 20 > height)
        buttonY = height - 20;
    controlList.push_back(new GuiButton(BUTTON_DONE, width / 2 - 50, buttonY, 100, 20,
                                        uiText("Done")));
}

void GuiServerInfo::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    std::string name;
    std::string host;
    std::string motd;
    std::string playerCount;
    long_t lag = -2;
    bool polled = false;
    // Only the rows that fit on the card are copied; the polling thread may
    // be appending to the live vector, so this stays under the state mutex.
    ServerActivityEntry activity[MAX_ACTIVITY_ROWS];
    std::size_t activityCount = 0;
    if (server != nullptr)
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        name = server->name;
        host = server->host;
        motd = server->motd;
        playerCount = server->playerCount;
        lag = server->lag;
        polled = server->polled;
        activityCount = std::min<std::size_t>(server->activity.size(), MAX_ACTIVITY_ROWS);
        const std::size_t first = server->activity.size() - activityCount;
        for (std::size_t i = 0; i < activityCount; ++i)
            activity[i] = server->activity[first + i];
    }

    const Layout layout = computeLayout(width, height);
    const int_t contentX = layout.panelX + 10;
    const int_t contentW = layout.panelW - 20;

    drawRect(layout.panelX - 1, layout.panelY - 1, layout.panelX + layout.panelW + 1,
             layout.panelY + layout.panelH + 1, 0x80000000);
    drawRect(layout.panelX, layout.panelY, layout.panelX + layout.panelW,
             layout.panelY + layout.panelH, 0xc0101010);
    drawHorizontalLine(layout.panelX, layout.panelX + layout.panelW, layout.panelY, 0x60ffffff);
    drawHorizontalLine(layout.panelX, layout.panelX + layout.panelW,
                       layout.panelY + layout.panelH - 1, 0x40000000);

    drawCenteredString(fontRenderer, uiText("Server Information"), width / 2,
                       layout.panelY + 8, 0xffffff);

    auto drawField = [&](const std::string &label, const std::string &value, int_t x, int_t y,
                         int_t availableWidth, int_t color) {
        const std::string labelText = label + ": ";
        drawString(fontRenderer, labelText, x, y, 0xaaaaaa);
        const int_t valueX = x + fontRenderer->getStringWidth(labelText);
        const int_t valueWidth = availableWidth - (valueX - x);
        if (valueWidth > 0)
            drawString(fontRenderer, fontRenderer->trimStringToWidth(value, valueWidth),
                       valueX, y, color);
    };

    drawField(uiText("Name"), name, contentX, layout.panelY + 26, contentW, 0xffffff);
    drawField(uiText("Domain"), host, contentX, layout.panelY + 40, contentW, 0xffffff);

    const int_t halfW = contentW / 2;
    drawField(uiText("Status"), statusText(polled, lag), contentX, layout.panelY + 54,
              halfW, statusColor(polled, lag));
    drawField(uiText("Ping"), pingText(polled, lag), contentX + halfW, layout.panelY + 54,
              halfW, statusColor(polled, lag));
    drawField(uiText("Players"), playerCount.empty() ? "\xC2\xA7" "8???" : playerCount,
              contentX, layout.panelY + 68, contentW, 0xffffff);
    drawField(uiText("Description"), motd.empty() ? "-" : motd, contentX,
              layout.panelY + 82, contentW, 0xc0c0c0);

    drawHorizontalLine(contentX, contentX + contentW, layout.panelY + 96, 0x40ffffff);
    drawString(fontRenderer, uiText("Recent activity"), contentX, layout.panelY + 102, 0xffffff);

    const int_t activityY = layout.panelY + 116;
    if (activityCount == 0)
    {
        drawString(fontRenderer, uiText("No recent activity yet."), contentX,
                   activityY, 0x808080);
    }
    else
    {
        const long_t now = System::currentTimeMillis();
        for (std::size_t i = 0; i < activityCount; ++i)
        {
            // Newest first.
            const ServerActivityEntry &entry = activity[activityCount - 1 - i];
            const int_t y = activityY + static_cast<int_t>(i) * ACTIVITY_ROW_HEIGHT;
            drawString(fontRenderer, relativeAge(now, entry.timestamp), contentX, y, 0x808080);
            if (entry.latency < 0)
            {
                drawString(fontRenderer, uiText("Offline"), contentX + 82, y, 0xff5555);
            }
            else
            {
                drawString(fontRenderer, std::to_string(entry.latency) + " ms",
                           contentX + 82, y, 0x55ff55);
            }
            if (!entry.playerCount.empty())
            {
                const int_t countX = contentX + contentW -
                                     fontRenderer->getStringWidth(entry.playerCount);
                drawString(fontRenderer, entry.playerCount, countX, y, 0xaaaaaa);
            }
        }
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

void GuiServerInfo::actionPerformed(GuiButton *button)
{
    if (button == nullptr)
        return;
    if (button->id == BUTTON_DONE && mc != nullptr)
        mc->displayGuiScreen(parentScreen);
}

void GuiServerInfo::keyTyped(char_t c, int_t key)
{
    if (c == 1 || key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        if (mc != nullptr)
            mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}
