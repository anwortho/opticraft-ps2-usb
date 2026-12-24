#include "LegacyUiTexture.h"
#include "LegacyUiTextureData.h"

#include "java/BufferedImage.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/NewFeatures.h"
#include "platform/TextureResidencyPolicy.h"
#include "platform/PlatformConfig.h"
#include "net/minecraft/src/Tessellator.h"
#include "platform/RenderAPI.h"
#include "stb_image.h"

#include <algorithm>
#include <cstring>
#include <memory>

namespace
{
LegacyUiTexture *&registryHead()
{
    static LegacyUiTexture *head = nullptr;
    return head;
}

// Decode one of the generated fallbacks (same PNGs the asset pack carries) and
// upload it directly. Used only when the runtime's assets.pak predates the
// Legacy art, so the ported menus still render their real textures instead of
// the grey fallback panel.
int_t createEmbeddedLegacyTexture(RenderEngine *engine, const char *path)
{
    const LegacyUiTextureData::EmbeddedTexture *asset = LegacyUiTextureData::find(path);
    if (engine == nullptr || asset == nullptr || asset->data == nullptr || asset->size == 0)
        return -1;

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *raw = stbi_load_from_memory(asset->data, static_cast<int>(asset->size),
                                               &width, &height, &channels, 4);
    if (raw == nullptr || width <= 0 || height <= 0)
    {
        if (raw != nullptr)
            stbi_image_free(raw);
        return -1;
    }

    try
    {
        const std::size_t byteCount = BufferedImage::checkedRgbaByteCount(width, height);
        std::unique_ptr<unsigned char[]> pixels(new unsigned char[byteCount]);
        std::memcpy(pixels.get(), raw, byteCount);
        stbi_image_free(raw);
        raw = nullptr;

        BufferedImage image(width, height, std::move(pixels));
        const int_t texture = engine->allocateAndSetupTexture(&image);
        if (texture <= 0)
            return -1;
        if (!renderTextureIsValid(texture))
        {
            engine->deleteTexture(texture);
            return -1;
        }
#if PLATFORM_PS2
        // Embedded fallbacks are owned by LegacyUiTexture and recreated from
        // the compiled-in PNG if needed; do not retain a full RGBA copy (the
        // 578x482 panel alone is >1 MB) on a 32 MB console.
        TextureResidencyPolicy::afterNamedTextureUpload(texture, false);
        engine->dropTextureImageCopy(texture);
#endif
        return texture;
    }
    catch (...)
    {
        if (raw != nullptr)
            stbi_image_free(raw);
        return -1;
    }
}
}

LegacyUiTexture::LegacyUiTexture(const char *resourcePath)
    : path(resourcePath), boundEngine(nullptr), texture(-1), resourceChecked(false),
      resourceAvailable(false), textureEmbedded(false), embeddedAttempted(false),
      embeddedRetryFrames(0), nextRegistered(registryHead())
{
    registryHead() = this;
}

void LegacyUiTexture::release(RenderEngine *engine)
{
    if (boundEngine != engine)
        return;
    if (textureEmbedded && engine != nullptr && texture >= 0 && renderTextureIsValid(texture))
        engine->deleteTexture(texture);
    texture = -1;
    textureEmbedded = false;
    embeddedAttempted = false;
    embeddedRetryFrames = 0;
}

void LegacyUiTexture::releaseWithPrefix(RenderEngine *engine, const char *prefix)
{
    if (engine == nullptr || prefix == nullptr)
        return;
    const std::size_t prefixLength = std::strlen(prefix);
    for (LegacyUiTexture *entry = registryHead(); entry != nullptr; entry = entry->nextRegistered)
    {
        if (entry->path != nullptr && std::strncmp(entry->path, prefix, prefixLength) == 0)
            entry->release(engine);
    }
}

void legacyReleaseScreenHeadroom(RenderEngine *engine)
{
#if PLATFORM_PS2
    if (engine == nullptr)
        return;

    // Drop every Legacy panel so the incoming screen only pays for its own
    // panel and controls, never the previous screen's cached art.
    static const char *const kLegacyPrefixes[] = {
        "/legacy/crafting/", "/legacy/creative/", "/legacy/villager/"
    };
    for (const char *prefix : kLegacyPrefixes)
    {
        LegacyUiTexture::releaseWithPrefix(engine, prefix);
        engine->releaseTexturesWithPrefix(prefix);
    }

    // In-world atlases that the active Legacy screen does not draw. RenderEngine
    // reloads each one on demand when the world/menu asks for it again.
    static const char *const kTransientPrefixes[] = {
        "/mob/", "/armor/", "/item/", "/art/",
        "/misc/", "/environment/", "/achievement/",
        "/title/", "/gui/newmainmenu/",
        "/legacy/title.png", "/legacy/title_ps2.png",
        "/legacy/panorama.png", "/legacy/panorama-night.png",
        "/legacy/logo1.png", "/legacy/logo2.png",
        "/gui/inventory.png", "/gui/crafting.png", "/gui/container.png",
        "/gui/furnace.png", "/gui/enchant.png", "/gui/alchemy.png",
        "/gui/trap.png", "/gui/allitems.png", "/gui/slot.png",
        "/gui/particles.png"
    };
    for (const char *prefix : kTransientPrefixes)
        engine->releaseTexturesWithPrefix(prefix);

    if (NewFeatures::available())
    {
        if (NewFeatures::enabledForCurrentWorld())
            NewFeatures::ensureAssets(engine);
        else
            NewFeatures::releaseTextures(engine);
    }
#else
    (void)engine;
#endif
}

int_t LegacyUiTexture::resolve(RenderEngine *engine)
{
    if (engine == nullptr || path == nullptr)
        return -1;

    // A texture pack switch hands out a different RenderEngine. Drop the cached id
    // instead of binding a handle that belongs to the previous pack.
    if (boundEngine != engine)
    {
        boundEngine = engine;
        texture = -1;
        resourceChecked = false;
        resourceAvailable = false;
        textureEmbedded = false;
        embeddedAttempted = false;
        embeddedRetryFrames = 0;
    }

    // hasResource() touches the pack index, so the miss is cached too: a missing
    // asset must not cost a lookup on every widget of every frame.
    if (!resourceChecked)
    {
        resourceAvailable = engine->hasResource(path);
        resourceChecked = true;
    }

    if (resourceAvailable && !textureEmbedded)
    {
        // [Issue #3 Fix]: Verify that the texture is actually loaded in RenderEngine before
        // returning the handle. If RenderEngine returned the missingTextureImage placeholder or
        // if the texture failed / is pending, return -1 so UI callers can activate clean procedural
        // fallbacks instead of binding the checkerboard error texture.
        if (texture >= 0 && renderTextureIsValid(texture) && engine->isTextureLoaded(path))
            return texture;

        const int_t resolved = engine->getTexture(path);
        if (renderTextureIsValid(resolved) && engine->isTextureLoaded(path))
        {
            texture = resolved;
            return texture;
        }
        texture = -1;
        if (engine->isTexturePending(path))
            return -1;
    }

    // The asset pack did not carry this Legacy texture (older runtime pak, custom
    // texture pack, or the load failed). Fall back to the copy embedded in the
    // executable and keep using it directly, independent of textureMap.
    if (textureEmbedded)
    {
        if (texture >= 0 && renderTextureIsValid(texture))
            return texture;
        texture = -1;
        textureEmbedded = false;
        embeddedAttempted = false;
        embeddedRetryFrames = 0;
    }
    if (!embeddedAttempted)
    {
        embeddedAttempted = true;
        texture = createEmbeddedLegacyTexture(engine, path);
        if (texture >= 0 && renderTextureIsValid(texture))
        {
            textureEmbedded = true;
            return texture;
        }
        texture = -1;
        embeddedRetryFrames = 120;
    }
    else if (embeddedRetryFrames > 0 && --embeddedRetryFrames <= 0)
    {
        embeddedAttempted = false;
    }
    return -1;
}

void legacyDrawUiTexture(int_t texture, int_t x, int_t y, int_t width, int_t height, float_t zLevel)
{
    if (texture < 0 || width <= 0 || height <= 0)
        return;

    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);
    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorRGBA_F(1.0f, 1.0f, 1.0f, 1.0f);
    tess->setColorOpaque_I(0xffffff);
    tess->addVertexWithUV(x, y + height, zLevel, 0.0, 1.0);
    tess->addVertexWithUV(x + width, y + height, zLevel, 1.0, 1.0);
    tess->addVertexWithUV(x + width, y, zLevel, 1.0, 0.0);
    tess->addVertexWithUV(x, y, zLevel, 0.0, 0.0);
    tess->draw();

    renderDisable(RenderCapability::Blend);
}

void legacyDrawUiTextureNineSlice(int_t texture, int_t x, int_t y, int_t width, int_t height,
    int_t spriteWidth, int_t spriteHeight, int_t border, float_t zLevel)
{
    if (texture < 0 || width <= 0 || height <= 0 || spriteWidth <= 0 || spriteHeight <= 0)
        return;
    if (border * 2 > width || border * 2 > height)
        border = std::min<int_t>(width, height) / 2;

    // Column / row edges in destination pixels and in texture space (0..1).
    const int_t dx[4] = { x, x + border, x + width - border, x + width };
    const int_t dy[4] = { y, y + border, y + height - border, y + height };
    const double ux[4] = { 0.0, (double)border / spriteWidth, 1.0 - (double)border / spriteWidth, 1.0 };
    const double uy[4] = { 0.0, (double)border / spriteHeight, 1.0 - (double)border / spriteHeight, 1.0 };

    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);
    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorRGBA_F(1.0f, 1.0f, 1.0f, 1.0f);
    tess->setColorOpaque_I(0xffffff);
    for (int_t row = 0; row < 3; ++row)
    {
        if (dy[row + 1] <= dy[row])
            continue;
        for (int_t column = 0; column < 3; ++column)
        {
            if (dx[column + 1] <= dx[column])
                continue;
            tess->addVertexWithUV(dx[column],     dy[row + 1], zLevel, ux[column],     uy[row + 1]);
            tess->addVertexWithUV(dx[column + 1], dy[row + 1], zLevel, ux[column + 1], uy[row + 1]);
            tess->addVertexWithUV(dx[column + 1], dy[row],     zLevel, ux[column + 1], uy[row]);
            tess->addVertexWithUV(dx[column],     dy[row],     zLevel, ux[column],     uy[row]);
        }
    }
    tess->draw();

    renderDisable(RenderCapability::Blend);
}
