#ifdef PS2_PLATFORM

#include "ps2/boot/Ps2BootModal.h"

namespace
{

void roundedFill(float x0, float y0, float x1, float y1, float cut,
                 int z, Ps2BootRenderer::Color color)
{
    Ps2BootRenderer::drawRect(x0 + cut, y0, x1 - cut, y1, z, color);
    Ps2BootRenderer::drawRect(x0, y0 + cut, x1, y1 - cut, z, color);
}

void horizontalBands(float x0, float y0, float x1, float y1, int z,
                     Ps2BootRenderer::Color top, Ps2BootRenderer::Color bottom)
{
    const int bands = 8;
    const float h = y1 - y0;
    for (int i = 0; i < bands; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(bands - 1);
        const float by0 = y0 + h * static_cast<float>(i) / static_cast<float>(bands);
        const float by1 = y0 + h * static_cast<float>(i + 1) / static_cast<float>(bands);
        Ps2BootRenderer::Color c;
        c.r = static_cast<unsigned char>(top.r + (bottom.r - top.r) * t);
        c.g = static_cast<unsigned char>(top.g + (bottom.g - top.g) * t);
        c.b = static_cast<unsigned char>(top.b + (bottom.b - top.b) * t);
        c.a = 0x80;
        Ps2BootRenderer::drawRect(x0, by0, x1, by1, z, c);
    }
}

} // namespace

namespace Ps2BootModal
{

void drawPanel(float x, float y, float width, float height, int z)
{
    const float cut = 4.0f;
    const float x1 = x + width;
    const float y1 = y + height;

    // Outer dark frame (slightly beveled like the in-game Legacy panel).
    roundedFill(x - 3.0f, y - 3.0f, x1 + 3.0f, y1 + 3.0f, cut + 2.0f, z, kPanelBorder);
    roundedFill(x, y, x1, y1, cut, z, kPanelFill);

    // Bright top/left bevel and dark bottom/right bevel.
    Ps2BootRenderer::drawRect(x + cut, y, x1 - cut, y + 3.0f, z, kPanelHi);
    Ps2BootRenderer::drawRect(x, y + cut, x + 3.0f, y1 - cut, z, kPanelHi);
    Ps2BootRenderer::drawRect(x + cut, y1 - 3.0f, x1 - cut, y1, z, kPanelLo);
    Ps2BootRenderer::drawRect(x1 - 3.0f, y + cut, x1, y1 - cut, z, kPanelLo);

    // Inner frame line, one pixel inside the bevel.
    Ps2BootRenderer::drawRect(x + 4.0f, y + 4.0f, x1 - 4.0f, y + 5.0f, z, kPanelLo);
    Ps2BootRenderer::drawRect(x + 4.0f, y + 4.0f, x + 5.0f, y1 - 4.0f, z, kPanelLo);
    Ps2BootRenderer::drawRect(x + 4.0f, y1 - 5.0f, x1 - 4.0f, y1 - 4.0f, z, kPanelHi);
    Ps2BootRenderer::drawRect(x1 - 5.0f, y + 4.0f, x1 - 4.0f, y1 - 4.0f, z, kPanelHi);
}

void drawButton(const Ps2BootRenderer::Texture &gui,
                float x, float y, float width, float height,
                bool selected, int z)
{
    if (Ps2BootRenderer::textureValid(gui) && gui.width > 0 && gui.height > 0)
    {
        // Original 1.2.5 gui.png rows: row 1 = normal gray, row 2 = selected
        // blue. Source button sprite is 200x20 at x=0, y=46+row*20.
        // gsKit's sprite texture UVs are in texture pixels (the same space
        // Ps2BootRenderer::drawText uses for font cells), not normalized.
        const int row = selected ? 2 : 1;
        const float texY = static_cast<float>(46 + row * 20);
        Ps2BootRenderer::drawTexture(gui,
                                     x, y, 0.0f, texY,
                                     x + width, y + height, 200.0f, texY + 20.0f,
                                     z, {128, 128, 128, 0x80});
        return;
    }

    // Procedural fallback (missing assets screen): classic beveled button.
    const float cut = 2.0f;
    roundedFill(x - 2.0f, y - 2.0f, x + width + 2.0f, y + height + 2.0f,
                cut, z, kPanelBorder);
    if (selected)
    {
        horizontalBands(x, y, x + width, y + height, z,
                        {126, 136, 191, 0x80}, {92, 102, 157, 0x80});
        Ps2BootRenderer::drawRect(x + 2.0f, y, x + width - 2.0f, y + 2.0f, z,
                                  {198, 206, 255, 0x80});
        Ps2BootRenderer::drawRect(x, y + 2.0f, x + 2.0f, y + height - 2.0f, z,
                                  {198, 206, 255, 0x80});
        Ps2BootRenderer::drawRect(x + 2.0f, y + height - 2.0f, x + width - 2.0f, y + height, z,
                                  {64, 74, 121, 0x80});
        Ps2BootRenderer::drawRect(x + width - 2.0f, y + 2.0f, x + width, y + height - 2.0f, z,
                                  {64, 74, 121, 0x80});
    }
    else
    {
        horizontalBands(x, y, x + width, y + height, z,
                        {198, 198, 198, 0x80}, {132, 132, 132, 0x80});
        Ps2BootRenderer::drawRect(x + 2.0f, y, x + width - 2.0f, y + 2.0f, z,
                                  {240, 240, 240, 0x80});
        Ps2BootRenderer::drawRect(x, y + 2.0f, x + 2.0f, y + height - 2.0f, z,
                                  {240, 240, 240, 0x80});
        Ps2BootRenderer::drawRect(x + 2.0f, y + height - 2.0f, x + width - 2.0f, y + height, z,
                                  {85, 85, 85, 0x80});
        Ps2BootRenderer::drawRect(x + width - 2.0f, y + 2.0f, x + width, y + height - 2.0f, z,
                                  {85, 85, 85, 0x80});
    }
}

} // namespace Ps2BootModal

#endif // PS2_PLATFORM
