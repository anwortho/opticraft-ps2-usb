#ifdef PS2_PLATFORM

#include "ps2/boot/SavesPromptPS2.h"
#include "ps2/boot/Ps2BootModal.h"
#include "ps2/boot/Ps2BootRenderer.h"
#include "ps2/input/Ps2UsbInput.h"
#include "ps2/storage/save/McSavePS2.h"
#include "ps2/storage/save/MassSavePS2.h"

#include <delaythread.h>
#include <libpad.h>
#include <tamtypes.h>

#include <algorithm>

namespace
{

static void sp_bg_draw(const Ps2BootRenderer::Texture& background, float width, float height, int z)
{
    Ps2BootRenderer::clear({0, 0, 0, 0x80});
    if (!Ps2BootRenderer::textureValid(background))
        return;

    Ps2BootRenderer::setTextureRepeat(true);
    Ps2BootRenderer::drawTexture(background,
                                 0.0f, 0.0f, 0.0f, 0.0f,
                                 width, height, width, height,
                                 z,
                                 {0x20, 0x20, 0x20, 0x80});
    Ps2BootRenderer::setTextureRepeat(false);
}

static void sp_str(const Ps2BootRenderer::Font& font,
                   float x, float y, int z,
                   const char* text, float scale, Ps2BootRenderer::Color color)
{
    Ps2BootRenderer::drawText(font, x, y, z, text, scale, color);
}

static void sp_str_cx(const Ps2BootRenderer::Font& font,
                      float centerX, float y, int z,
                      const char* text, float scale, Ps2BootRenderer::Color color)
{
    Ps2BootRenderer::drawTextCentered(font, centerX, y, z, text, scale, color);
}

// ---------------------------------------------------------------------------
// Pad input
// ---------------------------------------------------------------------------

static u16 s_sp_prev = 0xFFFF;
static void sp_pad_flush() { s_sp_prev = 0xFFFF; }

static u16 sp_pad_just() {
    u16 just = 0;
    int st = padGetState(0, 0);
    if (st != PAD_STATE_DISCONN && st != PAD_STATE_ERROR) {
        struct padButtonStatus pad = {};
        if (padRead(0, 0, &pad) && pad.mode != 0 && pad.btns != 0x0000) {
            u16 held = (u16)(0xFFFF ^ pad.btns);
            just = held & ~s_sp_prev;
            s_sp_prev = held;
        }
    }
    // The USB keyboard and mouse act as a virtual pad here too, so the prompt
    // answers to them without a controller; Ps2UsbInput only reports once its
    // init thread brought the drivers up (it never loads them from here).
    just |= Ps2UsbInput::pollBootButtons();
    return just;
}

// Right-aligned text: drawText/drawTextCentered cover left and center, but
// nothing right-aligns, and the language indicator needs to hug the panel's
// right edge regardless of which language's string is longer.
static void sp_str_rx(const Ps2BootRenderer::Font& font,
                      float rightX, float y, int z,
                      const char* text, float scale, Ps2BootRenderer::Color color)
{
    const float w = Ps2BootRenderer::textWidth(font, text, scale);
    Ps2BootRenderer::drawText(font, rightX - w, y, z, text, scale, color);
}

// A fixed scale is only ever right for one language's phrasing of a given
// line -- "Where do you want to save your worlds?" and its shorter Spanish
// equivalent do not need the same size to both fit the same box. Shrink
// toward (never past) maxWidth using the font's own measured width instead
// of a guessed constant, so both languages fit regardless of string length.
static float sp_fit_scale(const Ps2BootRenderer::Font& font, const char* text,
                          float desiredScale, float maxWidth)
{
    if (desiredScale <= 0.0f || text == nullptr || maxWidth <= 0.0f)
        return desiredScale;
    const float unitWidth = Ps2BootRenderer::textWidth(font, text, 1.0f);
    if (unitWidth <= 0.0f)
        return desiredScale;
    const float fitScale = maxWidth / unitWidth;
    return fitScale < desiredScale ? fitScale : desiredScale;
}

// ---------------------------------------------------------------------------
// Localized strings for ps2_show_saves_prompt. English is the default; SELECT
// toggles to Spanish and back. Spanish strings deliberately avoid accents and
// inverted punctuation (?/!) -- the existing prompts in this file already did
// the same, which only makes sense if the bitmap font (assets/font/default.png)
// does not cover those glyphs, so new strings follow the same convention
// rather than risk drawing missing/wrong characters.
struct SavePromptStrings
{
    const char* title;
    const char* subtitle;
    const char* noMassNote;
    const char* mcLabel;
    const char* mcDesc;
    const char* massLabel;
    const char* massDesc;
    const char* noneLabel;
    const char* noneDesc;
    const char* hint;
    const char* langToggle; // what SELECT does, shown so it's discoverable
};

static const SavePromptStrings kSavePromptEn = {
    "Where do you want to save your worlds?",
    "World saves are small, about 400KB each",
    "(USB drive not detected)",
    "Memory Card",
    "Save to the PS2 memory card",
    "USB Drive",
    "Save to the USB drive",
    "Don't Save",
    "Play without saving progress",
    "Left/Right Choose   X Confirm   Start Skip",
    "Select: Espanol"
};

static const SavePromptStrings kSavePromptEs = {
    "Donde quieres guardar tus mundos?",
    "Los mundos ocupan poco, unos 400KB cada uno",
    "(Pendrive no detectado)",
    "Tarjeta de memoria",
    "Guardar en la memory card del PS2",
    "Pendrive USB",
    "Guardar en el pendrive USB",
    "No guardar",
    "Jugar sin guardar el progreso",
    "Izq/Der Elegir   X Confirmar   Start Omitir",
    "Select: English"
};

} // namespace

// ---------------------------------------------------------------------------
// ps2_show_saves_prompt
// ---------------------------------------------------------------------------

SaveLocation ps2_show_saves_prompt() {
    if (!Ps2BootRenderer::ready()) return SAVE_LOC_NONE;

    const float W = static_cast<float>(Ps2BootRenderer::width());
    const float H = static_cast<float>(Ps2BootRenderer::height());
    const int   Z = 0xFFFF;

    bool has_mass = ps2_mass_connected();

    u32 vram_base = Ps2BootRenderer::checkpointVram();
    Ps2BootRenderer::Font font; bool has_font = Ps2BootRenderer::loadFontAsset("assets/font/default.png", font);
    Ps2BootRenderer::Texture bg; Ps2BootRenderer::loadTextureAsset("assets/gui/background.png", bg, Ps2BootRenderer::TextureFilter::Nearest, Ps2BootRenderer::TextureAlphaMode::SourceAlpha);
    Ps2BootRenderer::Texture gui; Ps2BootRenderer::loadTextureAsset("assets/gui/gui.png", gui, Ps2BootRenderer::TextureFilter::Nearest, Ps2BootRenderer::TextureAlphaMode::SourceAlpha);

    // Classic Legacy modal: light gray beveled panel + vanilla 1.2.5 buttons,
    // with the in-game proportional bitmap font and restrained embossed labels.
    const float PW = (W - 48.0f < 520.0f) ? (W - 48.0f) : 520.0f;
    const float PH = (H - 48.0f < 310.0f) ? (H - 48.0f) : 310.0f;
    const float PX = (W - PW) * 0.5f;
    const float PY = (H - PH) * 0.5f;
    const float cx = PX + PW * 0.5f;
    const float innerX0 = PX + 26.0f;
    const float innerX1 = PX + PW - 26.0f;
    const float innerW = innerX1 - innerX0;
    const float CS = has_font ? static_cast<float>(font.cell) : 8.0f;

    const Ps2BootRenderer::Color kEdgeLight = {205, 205, 205, 0x80};
    const Ps2BootRenderer::Color kButtonEdge = {64, 64, 64, 0x80};
    const Ps2BootRenderer::Color kSelectEdge = {82, 82, 20, 0x80};
    const auto drawShadowed = [](const Ps2BootRenderer::Font& f, float x, float y, int z,
                                 const char* text, float scale,
                                 Ps2BootRenderer::Color main, Ps2BootRenderer::Color edge) {
        Ps2BootRenderer::drawText(f, x + 1.0f, y + 1.0f, z, text, scale, edge);
        Ps2BootRenderer::drawText(f, x, y, z, text, scale, main);
    };
    const auto drawShadowedCentered = [&](float centerX, float y, int z, const char* text,
                                          float scale, Ps2BootRenderer::Color main,
                                          Ps2BootRenderer::Color edge) {
        const float w = Ps2BootRenderer::textWidth(font, text, scale);
        drawShadowed(font, centerX - w * 0.5f, y, z, text, scale, main, edge);
    };

    int s_lang = 0; // 0 = English (default every time the prompt opens), 1 = Spanish
    const SavePromptStrings* T = &kSavePromptEn;

    const int   BTN_COUNT = has_mass ? 3 : 2;
    const float BTN_H = 36.0f;
    const float BTN_GAP = 10.0f;
    const float BTN_W = (innerW < 400.0f) ? innerW : 400.0f;

    const int SEL_MC   = 0;
    const int SEL_MASS = 1;
    const int SEL_NONE = has_mass ? 2 : 1;

    int sel = SEL_MC, done = 0;
    sp_pad_flush();

    while (!done) {
        u16 just = sp_pad_just();
        if ((just & (PAD_LEFT  | PAD_L1)) && sel > 0)               sel--;
        if ((just & (PAD_RIGHT | PAD_R1)) && sel < BTN_COUNT - 1)   sel++;
        if (just & PAD_SELECT)                              s_lang ^= 1;
        if (just & PAD_CROSS)                                        done = 1;
        if (just & PAD_START)                                        done = 1; // START confirms current selection (Memory Card)
        if (just & (PAD_CIRCLE | PAD_TRIANGLE))             { sel = SEL_NONE; done = 1; }

        T = (s_lang == 0) ? &kSavePromptEn : &kSavePromptEs;

        sp_bg_draw(bg, W, H, Z);
        Ps2BootModal::drawPanel(PX, PY, PW, PH, Z);

        if (has_font) {
            const float titleScale = sp_fit_scale(font, T->title, 2.0f, innerW);
            const float subtitleScale = sp_fit_scale(font, T->subtitle, 1.15f, innerW);
            const float noteScale = sp_fit_scale(font, T->noMassNote, 1.15f, innerW);
            const float labelScale = 1.8f;
            const float helperScale = sp_fit_scale(font, T->noneDesc, 1.15f, innerW);

            const float titleH = CS * titleScale;
            const float subtitleH = CS * subtitleScale;
            const float noteH = has_mass ? 0.0f : CS * noteScale;
            const float buttonsH = static_cast<float>(BTN_COUNT) * BTN_H +
                static_cast<float>(BTN_COUNT - 1) * BTN_GAP;
            const float helperH = CS * helperScale;
            float contentH = titleH + 8.0f + subtitleH;
            if (!has_mass) contentH += 5.0f + noteH;
            contentH += 16.0f + buttonsH + 16.0f + helperH;

            const float hintY = PY + PH - 26.0f;
            const float topLimit = PY + 20.0f;
            const float bottomLimit = hintY - 14.0f;
            float y = topLimit + std::max(0.0f, (bottomLimit - topLimit - contentH) * 0.5f);

            drawShadowedCentered(cx, y, Z, T->title, titleScale,
                                 Ps2BootModal::kTextDark, kEdgeLight);
            y += titleH + 8.0f;

            drawShadowedCentered(cx, y, Z, T->subtitle, subtitleScale,
                                 Ps2BootModal::kTextDark, kEdgeLight);
            y += subtitleH;
            if (!has_mass) {
                y += 5.0f;
                drawShadowedCentered(cx, y, Z, T->noMassNote, noteScale,
                                     Ps2BootModal::kWarnRed, kEdgeLight);
                y += noteH;
            }
            y += 16.0f;

            const float buttonsX = cx - BTN_W * 0.5f;
            for (int i = 0; i < BTN_COUNT; ++i) {
                const float by = y + static_cast<float>(i) * (BTN_H + BTN_GAP);
                const bool selected = (sel == i);
                Ps2BootModal::drawButton(gui, buttonsX, by, BTN_W, BTN_H, selected, Z);
                const char* label = (i == SEL_MC) ? T->mcLabel
                                  : (has_mass && i == SEL_MASS) ? T->massLabel
                                  : T->noneLabel;
                const float ls = sp_fit_scale(font, label, labelScale, BTN_W - 28.0f);
                const float lw = Ps2BootRenderer::textWidth(font, label, ls);
                drawShadowed(font, cx - lw * 0.5f, by + (BTN_H - CS * ls) * 0.5f, Z,
                             label, ls,
                             selected ? Ps2BootModal::kSelectText : Ps2BootModal::kButtonText,
                             selected ? kSelectEdge : kButtonEdge);
            }

            const char* helperText = T->noneDesc;
            if (sel == SEL_MC)                         helperText = T->mcDesc;
            else if (has_mass && sel == SEL_MASS)      helperText = T->massDesc;
            const float hs = sp_fit_scale(font, helperText, helperScale, innerW);
            drawShadowedCentered(cx, y + buttonsH + 16.0f, Z, helperText, hs,
                                 Ps2BootModal::kTextDark, kEdgeLight);

            Ps2BootRenderer::drawRect(innerX0, hintY - 10.0f, innerX1, hintY - 9.0f, Z, Ps2BootModal::kPanelLo);

            const float langScale = sp_fit_scale(font, T->langToggle, 1.0f, innerW * 0.38f);
            const float langW = Ps2BootRenderer::textWidth(font, T->langToggle, langScale);
            drawShadowed(font, innerX1 - langW, hintY, Z, T->langToggle, langScale,
                         Ps2BootModal::kTextDark, kEdgeLight);
            const float hintScale = sp_fit_scale(font, T->hint, 1.0f, innerW - langW - 12.0f);
            drawShadowed(font, innerX0, hintY, Z, T->hint, hintScale,
                         Ps2BootModal::kTextDark, kEdgeLight);
        }

        Ps2BootRenderer::present();
    }

    Ps2BootRenderer::destroyFont(font);
    Ps2BootRenderer::destroyTexture(gui);
    Ps2BootRenderer::destroyTexture(bg);
    Ps2BootRenderer::restoreVram(vram_base);
    Ps2BootRenderer::resetAlpha();

    if (sel == SEL_MC)                  return SAVE_LOC_MC;
    if (has_mass && sel == SEL_MASS)    return SAVE_LOC_MASS;
    return SAVE_LOC_NONE;
}

// ---------------------------------------------------------------------------
// ps2_show_format_prompt
// ---------------------------------------------------------------------------

bool ps2_show_format_prompt() {
    if (!Ps2BootRenderer::ready()) return false;

    const float W = static_cast<float>(Ps2BootRenderer::width());
    const float H = static_cast<float>(Ps2BootRenderer::height());
    const int   Z = 0xFFFF;

    u32 vram_base = Ps2BootRenderer::checkpointVram();
    Ps2BootRenderer::Font font; bool has_font = Ps2BootRenderer::loadFontAsset("assets/font/default.png", font);
    Ps2BootRenderer::Texture bg; Ps2BootRenderer::loadTextureAsset("assets/gui/background.png", bg, Ps2BootRenderer::TextureFilter::Nearest, Ps2BootRenderer::TextureAlphaMode::SourceAlpha);
    Ps2BootRenderer::Texture gui; Ps2BootRenderer::loadTextureAsset("assets/gui/gui.png", gui, Ps2BootRenderer::TextureFilter::Nearest, Ps2BootRenderer::TextureAlphaMode::SourceAlpha);

    const float PW = (W - 48.0f < 520.0f) ? (W - 48.0f) : 520.0f;
    const float PH = (H - 48.0f < 300.0f) ? (H - 48.0f) : 300.0f;
    const float PX = (W - PW) * 0.5f;
    const float PY = (H - PH) * 0.5f;
    const float cx = PX + PW * 0.5f;
    const float innerX0 = PX + 26.0f;
    const float innerX1 = PX + PW - 26.0f;
    const float innerW = innerX1 - innerX0;
    const float CS = has_font ? static_cast<float>(font.cell) : 8.0f;

    const float BTN_W = (innerW - 24.0f) * 0.5f < 170.0f ? (innerW - 24.0f) * 0.5f : 170.0f;
    const float BTN_H = 32.0f;
    const float BTN_GAP = 24.0f;
    const float BTN_Y = PY + PH - 72.0f;
    const float BTN_LEFT_X = cx - BTN_W - BTN_GAP * 0.5f;
    const float BTN_RIGHT_X = cx + BTN_GAP * 0.5f;

    int sel = 1, done = 0; // default on NO (safe)
    sp_pad_flush();

    while (!done) {
        u16 just = sp_pad_just();
        if (just & (PAD_LEFT  | PAD_L1))                    sel = 0;
        if (just & (PAD_RIGHT | PAD_R1))                    sel = 1;
        if (just & PAD_CROSS)                               done = 1;
        if (just & (PAD_CIRCLE | PAD_TRIANGLE | PAD_START)) { sel = 1; done = 1; }

        sp_bg_draw(bg, W, H, Z);
        Ps2BootModal::drawPanel(PX, PY, PW, PH, Z);

        if (has_font) {
            const char* titleText = "FORMAT MEMORY CARD";
            const float titleScale = sp_fit_scale(font, titleText, 1.8f, innerW);
            sp_str_cx(font, cx, PY + 24.0f, Z, titleText, titleScale, Ps2BootModal::kTextDark);

            float tx = innerX0, ty = PY + 68.0f;
            const float bodyScale = 1.1f;
            const float lineStep = CS * bodyScale + 5.0f;
            sp_str(font, tx, ty, Z, "Memory Card is not formatted.", bodyScale, Ps2BootModal::kTextDark);
            ty += lineStep;
            sp_str(font, tx, ty, Z, "Do you want to format it?", bodyScale, Ps2BootModal::kTextDark);
            ty += lineStep + 8.0f;
            sp_str(font, tx, ty, Z, "La Memory Card no esta formateada.", bodyScale, Ps2BootModal::kTextMuted);
            ty += lineStep;
            sp_str(font, tx, ty, Z, "Quieres formatearla?", bodyScale, Ps2BootModal::kTextMuted);
            ty += lineStep + 8.0f;
            sp_str_cx(font, cx, ty, Z, "WARNING: erases all data!", 1.15f, Ps2BootModal::kWarnRed);

            // YES = left, NO = right (default focus on NO).
            {
                const bool selected = (sel == 0);
                Ps2BootModal::drawButton(gui, BTN_LEFT_X, BTN_Y, BTN_W, BTN_H, selected, Z);
                const float ls = sp_fit_scale(font, "YES", 1.5f, BTN_W - 20.0f);
                sp_str_cx(font, BTN_LEFT_X + BTN_W * 0.5f,
                          BTN_Y + (BTN_H - CS * ls) * 0.5f, Z, "YES", ls,
                          selected ? Ps2BootModal::kSelectText : Ps2BootModal::kButtonText);
            }
            {
                const bool selected = (sel == 1);
                Ps2BootModal::drawButton(gui, BTN_RIGHT_X, BTN_Y, BTN_W, BTN_H, selected, Z);
                const float ls = sp_fit_scale(font, "NO", 1.5f, BTN_W - 20.0f);
                sp_str_cx(font, BTN_RIGHT_X + BTN_W * 0.5f,
                          BTN_Y + (BTN_H - CS * ls) * 0.5f, Z, "NO", ls,
                          selected ? Ps2BootModal::kSelectText : Ps2BootModal::kButtonText);
            }

            const char* hint = "X:Confirm  O/Start:Cancel";
            const float hintScale = sp_fit_scale(font, hint, 0.9f, innerW);
            sp_str_cx(font, cx, PY + PH - 26.0f, Z, hint, hintScale, Ps2BootModal::kTextDark);
        }

        Ps2BootRenderer::present();
    }

    Ps2BootRenderer::destroyFont(font);
    Ps2BootRenderer::destroyTexture(gui);
    Ps2BootRenderer::destroyTexture(bg);
    Ps2BootRenderer::restoreVram(vram_base);
    Ps2BootRenderer::resetAlpha();

    return (sel == 0);
}

// ---------------------------------------------------------------------------
// ps2_do_format_mc — progress screen, delegates operation to McSavePS2
// ---------------------------------------------------------------------------

bool ps2_do_format_mc() {
    if (!Ps2BootRenderer::ready()) return false;

    const float W = static_cast<float>(Ps2BootRenderer::width());
    const float H = static_cast<float>(Ps2BootRenderer::height());
    const int   Z = 0xFFFF;

    u32 vram_base = Ps2BootRenderer::checkpointVram();
    Ps2BootRenderer::Font font; bool has_font = Ps2BootRenderer::loadFontAsset("assets/font/default.png", font);
    Ps2BootRenderer::Texture bg; Ps2BootRenderer::loadTextureAsset("assets/gui/background.png", bg, Ps2BootRenderer::TextureFilter::Nearest, Ps2BootRenderer::TextureAlphaMode::SourceAlpha);

    const float PW = (W - 48.0f < 420.0f) ? (W - 48.0f) : 420.0f;
    const float PH = (H - 48.0f < 180.0f) ? (H - 48.0f) : 180.0f;
    const float PX = (W - PW) * 0.5f;
    const float PY = (H - PH) * 0.5f;
    const float cx = PX + PW * 0.5f;
    const float CS = has_font ? static_cast<float>(font.cell) : 8.0f;

    if (!ps2_mc_format_start()) {
        Ps2BootRenderer::destroyFont(font);
        Ps2BootRenderer::destroyTexture(bg);
        Ps2BootRenderer::restoreVram(vram_base);
        return false;
    }

    static const char* const DOTS[] = { ".", "..", "...", "...." };
    int frame = 0;
    bool success = false;

    for (int tick = 0; tick < 600; tick++) {
        int result = -1;
        int status = ps2_mc_format_poll(&result);
        if (status == 1)  { success = (result >= 0); break; }
        if (status == -1) { break; }

        sp_bg_draw(bg, W, H, Z);
        Ps2BootModal::drawPanel(PX, PY, PW, PH, Z);

        if (has_font) {
            sp_str_cx(font, cx, PY + 24.0f, Z, "FORMATTING", 1.8f, Ps2BootModal::kTextDark);
            sp_str_cx(font, cx, PY + 74.0f, Z, "Formatting Memory Card", 1.15f, Ps2BootModal::kTextDark);
            sp_str_cx(font, cx, PY + 74.0f + CS * 1.15f + 12.0f, Z, DOTS[frame & 3], 1.4f, Ps2BootModal::kTextMuted);
        }

        Ps2BootRenderer::present();

        frame++;
        DelayThread(50000);
    }

    Ps2BootRenderer::destroyFont(font);
    Ps2BootRenderer::destroyTexture(bg);
    Ps2BootRenderer::restoreVram(vram_base);
    Ps2BootRenderer::resetAlpha();

    return success;
}

#endif // PS2_PLATFORM
