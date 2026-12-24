#include "pc/render/software/PcSoftwareTextures.h"

#if PLATFORM_PC

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include "pc/render/software/PcSoftwareInternal.h"

namespace
{
std::unordered_map<int, PcSoftwareTextureRecord> g_textures;
int g_nextTextureId = 1;
int g_boundTextures[2] = {0, 0};

inline int getActiveBoundTextureId()
{
    const int unit = pcSoftwareState().activeTextureUnit;
    return (unit >= 0 && unit < 2) ? g_boundTextures[unit] : g_boundTextures[0];
}
}

void pcSoftwareGenerateTextures(int count, int* textures)
{
    if (textures == nullptr || count <= 0)
        return;
    for (int i = 0; i < count; ++i)
    {
        const int id = g_nextTextureId++;
        g_textures[id] = PcSoftwareTextureRecord{};
        textures[i] = id;
    }
}

void pcSoftwareDeleteTextures(int count, const int* textures)
{
    if (textures == nullptr || count <= 0)
        return;
    for (int i = 0; i < count; ++i)
    {
        const int id = textures[i];
        g_textures.erase(id);
        if (g_boundTextures[0] == id)
            g_boundTextures[0] = 0;
        if (g_boundTextures[1] == id)
            g_boundTextures[1] = 0;
    }
}

bool pcSoftwareTextureIsValid(int texture)
{
    return texture > 0 && g_textures.find(texture) != g_textures.end();
}

void pcSoftwareBindTexture(int unit, int texture)
{
    if (unit >= 0 && unit < 2)
        g_boundTextures[unit] = texture;
}

int pcSoftwareGetBoundTexture(int unit)
{
    if (unit >= 0 && unit < 2)
        return g_boundTextures[unit];
    return 0;
}

PcSoftwareTextureRecord* pcSoftwareGetTextureRecord(int texture)
{
    auto it = g_textures.find(texture);
    return it != g_textures.end() ? &it->second : nullptr;
}

void pcSoftwareTextureImageRgba(int level, int width, int height, const void* pixels)
{
    (void)level;
    const int currentId = getActiveBoundTextureId();
    if (currentId <= 0 || width <= 0 || height <= 0)
        return;

    auto& rec = g_textures[currentId];
    rec.width = width;
    rec.height = height;
    rec.pixels.resize(static_cast<std::size_t>(width) * height);

    if (pixels != nullptr)
    {
        const unsigned char* src = static_cast<const unsigned char*>(pixels);
        const std::size_t total = static_cast<std::size_t>(width) * height;
        for (std::size_t i = 0; i < total; ++i)
        {
            const std::uint32_t r = src[i * 4 + 0];
            const std::uint32_t g = src[i * 4 + 1];
            const std::uint32_t b = src[i * 4 + 2];
            const std::uint32_t a = src[i * 4 + 3];
            rec.pixels[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    else
    {
        std::fill(rec.pixels.begin(), rec.pixels.end(), 0xFFFFFFFFu);
    }
}

void pcSoftwareTextureSubImageRgba(int level, int x, int y, int width, int height, const void* pixels)
{
    (void)level;
    const int currentId = getActiveBoundTextureId();
    if (currentId <= 0 || pixels == nullptr || width <= 0 || height <= 0)
        return;

    auto it = g_textures.find(currentId);
    if (it == g_textures.end())
        return;

    auto& rec = it->second;
    if (rec.width <= 0 || rec.height <= 0 || rec.pixels.empty())
        return;

    const unsigned char* src = static_cast<const unsigned char*>(pixels);
    for (int row = 0; row < height; ++row)
    {
        const int dstY = y + row;
        if (dstY < 0 || dstY >= rec.height)
            continue;

        for (int col = 0; col < width; ++col)
        {
            const int dstX = x + col;
            if (dstX < 0 || dstX >= rec.width)
                continue;

            const std::size_t srcIdx = (static_cast<std::size_t>(row) * width + col) * 4u;
            const std::uint32_t r = src[srcIdx + 0];
            const std::uint32_t g = src[srcIdx + 1];
            const std::uint32_t b = src[srcIdx + 2];
            const std::uint32_t a = src[srcIdx + 3];
            rec.pixels[static_cast<std::size_t>(dstY) * rec.width + dstX] =
                (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
}

void pcSoftwareTextureParameters(bool blur, bool mipmaps, bool clamp)
{
    (void)mipmaps;
    // Lightmap coordinates are always generated at 16x16 texel centres
    // ((brightness + 8) / 256 * 16), so LINEAR buys nothing there and costs
    // four fetches per terrain pixel in the CPU rasterizer.
    if (pcSoftwareState().activeTextureUnit == 1)
        blur = false;
    const int currentId = getActiveBoundTextureId();
    auto it = g_textures.find(currentId);
    if (it != g_textures.end())
    {
        it->second.blur = blur;
        it->second.clamp = clamp;
    }
}

bool pcSoftwareTextureBeginUpload(int texture, int width, int height, int maxLevel,
                                  bool blur, bool clamp, bool tileAtlas, bool highPrecision)
{
    (void)tileAtlas;
    (void)highPrecision;
    auto& rec = g_textures[texture];
    rec.width = width;
    rec.height = height;
    rec.maxLevel = maxLevel;
    rec.blur = blur;
    rec.clamp = clamp;
    rec.pixels.resize(static_cast<std::size_t>(width) * height);
    return true;
}

void pcSoftwareResetTextures()
{
    g_textures.clear();
    g_boundTextures[0] = 0;
    g_boundTextures[1] = 0;
}

namespace
{
inline float wrapUnit(float value)
{
    value -= std::floor(value);
    return value < 0.0f ? value + 1.0f : value;
}

inline int wrapIndex(int value, int size)
{
    value %= size;
    return value < 0 ? value + size : value;
}

// t is a 0..256 fixed-point blend factor.
inline std::uint32_t lerpArgb(std::uint32_t a, std::uint32_t b, int t)
{
    auto lerpChannel = [t](std::uint32_t ca, std::uint32_t cb) {
        return static_cast<std::uint32_t>((ca * (256 - t) + cb * t) >> 8);
    };
    return (lerpChannel((a >> 24) & 0xFF, (b >> 24) & 0xFF) << 24) |
           (lerpChannel((a >> 16) & 0xFF, (b >> 16) & 0xFF) << 16) |
           (lerpChannel((a >> 8) & 0xFF, (b >> 8) & 0xFF) << 8) |
            lerpChannel(a & 0xFF, b & 0xFF);
}
}

std::uint32_t pcSoftwareSampleTexelRgba(const PcSoftwareTextureRecord& rec, float u, float v)
{
    if (rec.pixels.empty() || rec.width <= 0 || rec.height <= 0)
        return 0xFFFFFFFFu;

    const int width = rec.width;
    const int height = rec.height;

    if (!rec.blur)
    {
        float su = rec.clamp ? std::clamp(u, 0.0f, 1.0f) : wrapUnit(u);
        float sv = rec.clamp ? std::clamp(v, 0.0f, 1.0f) : wrapUnit(v);
        int px = static_cast<int>(su * width);
        int py = static_cast<int>(sv * height);
        px = std::clamp(px, 0, width - 1);
        py = std::clamp(py, 0, height - 1);
        return rec.pixels[static_cast<std::size_t>(py) * width + px];
    }

    // GL_LINEAR samples texel centres. Wrapping/clamping is applied to the
    // integer addresses, not to the continuous coordinate, so the seam between
    // wrapped texels interpolates correctly.
    const float x = u * static_cast<float>(width) - 0.5f;
    const float y = v * static_cast<float>(height) - 0.5f;
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));

    int x0 = ix, x1 = ix + 1;
    int y0 = iy, y1 = iy + 1;
    if (rec.clamp)
    {
        x0 = std::clamp(x0, 0, width - 1);
        x1 = std::clamp(x1, 0, width - 1);
        y0 = std::clamp(y0, 0, height - 1);
        y1 = std::clamp(y1, 0, height - 1);
    }
    else
    {
        x0 = wrapIndex(x0, width);
        x1 = wrapIndex(x1, width);
        y0 = wrapIndex(y0, height);
        y1 = wrapIndex(y1, height);
    }

    int tx = static_cast<int>((x - static_cast<float>(ix)) * 256.0f + 0.5f);
    int ty = static_cast<int>((y - static_cast<float>(iy)) * 256.0f + 0.5f);
    tx = std::clamp(tx, 0, 256);
    ty = std::clamp(ty, 0, 256);

    const std::uint32_t c00 = rec.pixels[static_cast<std::size_t>(y0) * width + x0];
    const std::uint32_t c10 = rec.pixels[static_cast<std::size_t>(y0) * width + x1];
    const std::uint32_t c01 = rec.pixels[static_cast<std::size_t>(y1) * width + x0];
    const std::uint32_t c11 = rec.pixels[static_cast<std::size_t>(y1) * width + x1];
    return lerpArgb(lerpArgb(c00, c10, tx), lerpArgb(c01, c11, tx), ty);
}

void pcSoftwareSampleTexture(int unit, float u, float v, float& r, float& g, float& b, float& a)
{
    if (unit < 0 || unit >= 2)
    {
        r = g = b = a = 1.0f;
        return;
    }

    const int texId = g_boundTextures[unit];
    auto it = g_textures.find(texId);
    if (it == g_textures.end())
    {
        r = g = b = a = 1.0f;
        return;
    }

    const std::uint32_t val = pcSoftwareSampleTexelRgba(it->second, u, v);
    r = static_cast<float>((val >> 16) & 0xFF) * (1.0f / 255.0f);
    g = static_cast<float>((val >> 8) & 0xFF) * (1.0f / 255.0f);
    b = static_cast<float>(val & 0xFF) * (1.0f / 255.0f);
    a = static_cast<float>((val >> 24) & 0xFF) * (1.0f / 255.0f);
}

#endif
