#ifdef PS2_PLATFORM

#include "ps2/boot/Ps2BootScreen.h"
#include "ps2/boot/Ps2BootModal.h"
#include "ps2/boot/Ps2BootRenderer.h"
#include "ps2/boot/Ps2BootText.h"
#include "ps2/input/Ps2UsbInput.h"
#include "platform/Log.h"

#include <delaythread.h>
#include <kernel.h>
#include <libpad.h>
#include <tamtypes.h>

#include "ps2/storage/assets/Ps2AssetLocator.h"

namespace
{

constexpr int kTextZ = 0xFFFF;

// Same polling contract as the other boot prompts: one just-pressed edge per
// frame, with the USB keyboard/mouse acting as a virtual pad when available.
u16 s_noDataPrev = 0xFFFF;

u16 pollBootJust()
{
    u16 just = 0;
    int st = padGetState(0, 0);
    if (st != PAD_STATE_DISCONN && st != PAD_STATE_ERROR)
    {
        struct padButtonStatus pad = {};
        if (padRead(0, 0, &pad) && pad.mode != 0 && pad.btns != 0x0000)
        {
            u16 held = static_cast<u16>(0xFFFF ^ pad.btns);
            just = held & static_cast<u16>(~s_noDataPrev);
            s_noDataPrev = held;
        }
    }
    just |= Ps2UsbInput::pollBootButtons();
    return just;
}

float fitScale(const char *text, float desiredScale, float maxWidth)
{
    if (desiredScale <= 0.0f || text == nullptr || maxWidth <= 0.0f)
        return desiredScale;
    const float unitWidth = Ps2BootText::textWidth(text, 1.0f);
    if (unitWidth <= 0.0f)
        return desiredScale;
    const float fit = maxWidth / unitWidth;
    return fit < desiredScale ? fit : desiredScale;
}

void drawCenteredText(const char *text, float centerX, float y, float desiredScale,
                      float maxWidth, Ps2BootRenderer::Color color)
{
    const float scale = fitScale(text, desiredScale, maxWidth);
    Ps2BootText::drawCentered(centerX, y, kTextZ, text, scale, color);
}

// Classic "missing assets" icon: a small chest with a red X over it, drawn
// procedurally because no asset pak is mounted when this screen appears.
void drawChestNotFoundIcon(float cx, float top, int z)
{
    const float halfW = 23.0f;
    const float height = 38.0f;
    const float x0 = cx - halfW;
    const float x1 = cx + halfW;
    const float y0 = top;
    const float y1 = top + height;

    const Ps2BootRenderer::Color kOutline = {0, 0, 0, 0x80};
    const Ps2BootRenderer::Color kWood    = {150, 101, 45, 0x80};
    const Ps2BootRenderer::Color kWoodHi  = {183, 130, 62, 0x80};
    const Ps2BootRenderer::Color kWoodLo  = {106, 68, 28, 0x80};
    const Ps2BootRenderer::Color kLatch   = {238, 208, 92, 0x80};
    const Ps2BootRenderer::Color kRed     = {222, 42, 42, 0x80};
    const Ps2BootRenderer::Color kRedDark = {120, 16, 16, 0x80};

    // Chest body + lid.
    Ps2BootRenderer::drawRect(x0 - 2.0f, y0 - 2.0f, x1 + 2.0f, y1 + 2.0f, z, kOutline);
    Ps2BootRenderer::drawRect(x0, y0, x1, y1, z, kWood);
    Ps2BootRenderer::drawRect(x0, y0, x1, y0 + 12.0f, z, kWoodHi);
    Ps2BootRenderer::drawRect(x0, y0 + 12.0f, x1, y0 + 14.0f, z, kWoodLo);
    Ps2BootRenderer::drawRect(x0, y1 - 6.0f, x1, y1, z, kWoodLo);
    Ps2BootRenderer::drawRect(x0 + 6.0f, y0 + 4.0f, x1 - 6.0f, y0 + 10.0f, z, kWoodHi);

    // Latch.
    Ps2BootRenderer::drawRect(cx - 5.0f, y0 + 10.0f, cx + 5.0f, y0 + 20.0f, z, kOutline);
    Ps2BootRenderer::drawRect(cx - 3.0f, y0 + 12.0f, cx + 3.0f, y0 + 18.0f, z, kLatch);

    // Red X over the chest.
    const float size = 34.0f;
    const float sx = cx - size * 0.5f;
    const float sy = y0 - 5.0f;
    for (int i = 0; i <= 16; ++i)
    {
        const float t = static_cast<float>(i) / 16.0f;
        const float ax = sx + t * size;
        const float ay = sy + t * size;
        const float bx = sx + size - t * size;
        const float by = sy + t * size;
        Ps2BootRenderer::drawRect(ax - 4.0f, ay - 4.0f, ax + 4.0f, ay + 4.0f, z, kOutline);
        Ps2BootRenderer::drawRect(bx - 4.0f, by - 4.0f, bx + 4.0f, by + 4.0f, z, kOutline);
        Ps2BootRenderer::drawRect(ax - 2.0f, ay - 2.0f, ax + 2.0f, ay + 2.0f, z, kRed);
        Ps2BootRenderer::drawRect(bx - 2.0f, by - 2.0f, bx + 2.0f, by + 2.0f, z, kRed);
    }
    Ps2BootRenderer::drawRect(cx - 2.0f, sy + size * 0.5f - 2.0f,
                              cx + 2.0f, sy + size * 0.5f + 2.0f, z, kRedDark);
}

[[noreturn]] void returnToPs2Menu()
{
    MC_LOG_INFO("platform", "[PS2] missing assets: returning to the PS2 menu\n");
    // ExecOSD performs a clean return to the PS2 browser/home menu on real
    // hardware (and resets the virtual console in PCSX2) instead of leaving
    // the console stuck on a dead-end error screen.
    ExecOSD(0, nullptr);
    for (;;)
        Exit(0);
}

void drawMissingAssetsScreen()
{
    const float W = static_cast<float>(Ps2BootRenderer::width());
    const float H = static_cast<float>(Ps2BootRenderer::height());
    const int Z = 0xFFFF;

    Ps2BootRenderer::setAlphaBlend(false);
    Ps2BootRenderer::clear({0, 0, 0, 0x80});

    const float panelW = (W - 48.0f < 520.0f) ? (W - 48.0f) : 520.0f;
    const float panelH = (H - 64.0f < 340.0f) ? (H - 64.0f) : 340.0f;
    const float panelX = (W - panelW) * 0.5f;
    const float panelY = (H - panelH) * 0.5f;
    const float cx = W * 0.5f;
    const float innerW = panelW - 56.0f;

    Ps2BootModal::drawPanel(panelX, panelY, panelW, panelH, Z);

    drawChestNotFoundIcon(cx, panelY + 24.0f, Z);

    drawCenteredText("\"assets.pak\" Not Found", cx, panelY + 84.0f,
                     2.35f, innerW, Ps2BootModal::kTextDark);

    const char *lines[3] = {
        "This game requires assets.pak to work.",
        "PS2: copy the game folder to mass:/OptiCraftHeritage/",
        "PCSX2: enable \"Host Filesystem\" in settings."
    };
    float ty = panelY + 128.0f;
    for (int i = 0; i < 3; ++i)
    {
        drawCenteredText(lines[i], cx, ty, 1.5f, innerW, Ps2BootModal::kTextDark);
        ty += 23.0f;
    }

    const float buttonW = panelW - 120.0f;
    const float buttonH = 40.0f;
    const float buttonX = panelX + 60.0f;
    const float buttonY = panelY + panelH - 74.0f;

    static Ps2BootRenderer::Texture noGui;
    Ps2BootModal::drawButton(noGui, buttonX, buttonY, buttonW, buttonH, true, Z);

    const char *buttonLabel = "Return to PS2 Menu";
    const float labelScale = fitScale(buttonLabel, 2.2f, buttonW - 24.0f);
    Ps2BootText::drawCentered(cx,
                              buttonY + (buttonH - 7.0f * labelScale) * 0.5f,
                              Z, buttonLabel, labelScale, Ps2BootModal::kSelectText);

    Ps2BootRenderer::present();
}

} // namespace

[[noreturn]] void ps2HaltNoData()
{
    s_noDataPrev = 0xFFFF;
    Ps2UsbInput::pollBootButtons();

    for (;;)
    {
        const u16 just = pollBootJust();
        if ((just & (PAD_CROSS | PAD_CIRCLE | PAD_START)) != 0)
            returnToPs2Menu();

        drawMissingAssetsScreen();
        DelayThread(16000);
    }
}

[[noreturn]] void ps2HaltBlack()
{
    for (;;) {
        Ps2BootRenderer::clear({0, 0, 0, 0x80});
        Ps2BootRenderer::present();
        DelayThread(1000000);
    }
}

#endif // PS2_PLATFORM
