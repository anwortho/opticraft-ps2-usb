#pragma once

#include "Block.h"
#include "BlockGrass.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "Tessellator.h"
#include "WorldModeIcon.h"
#include "platform/RenderAPI.h"

struct WorldModeBlockSpec
{
    Block *block;
    int_t side;
};

inline WorldModeBlockSpec worldModeBlockSpec(int_t gameType, bool hardcore)
{
    switch (worldModeIconKind(gameType, hardcore))
    {
    case WorldModeIconKind::Hardcore:
        return {Block::netherrack, 2};
    case WorldModeIconKind::Creative:
        return {Block::bookShelf, 2};
    case WorldModeIconKind::Survival:
        // Side 1 is the top face of Block::grass so green grass tint matches
        // the grass-top atlas tile rather than tinting the dirt bottom/side.
        return {Block::grass, 1};
    case WorldModeIconKind::Other:
    default:
        return {Block::cobblestone, 2};
    }
}

inline void drawBlockIconTile(Minecraft *mc, Block *block, int_t side,
                              int_t x, int_t y, float_t zLevel,
                              int_t size = 16)
{
    if (mc == nullptr || mc->renderEngine == nullptr || block == nullptr || size <= 0)
        return;

    constexpr float_t ATLAS_SIZE = 256.0f;
    constexpr float_t TILE_SIZE = 16.0f;
    constexpr float_t TEXEL_INSET = 0.01f;

    const int_t textureIndex = block->getBlockTextureFromSide(side);
    const int_t tileX = textureIndex & 15;
    const int_t tileY = textureIndex >> 4;
    const float_t u0 = (tileX * TILE_SIZE + TEXEL_INSET) / ATLAS_SIZE;
    const float_t v0 = (tileY * TILE_SIZE + TEXEL_INSET) / ATLAS_SIZE;
    const float_t u1 = ((tileX + 1) * TILE_SIZE - TEXEL_INSET) / ATLAS_SIZE;
    const float_t v1 = ((tileY + 1) * TILE_SIZE - TEXEL_INSET) / ATLAS_SIZE;

    const int_t tint = block->getRenderColor(0);
    const float_t red = static_cast<float_t>((tint >> 16) & 255) / 255.0f;
    const float_t green = static_cast<float_t>((tint >> 8) & 255) / 255.0f;
    const float_t blue = static_cast<float_t>(tint & 255) / 255.0f;

    renderEnable(RenderCapability::Texture2D);
    renderBindTexture(mc->renderEngine->getTexture("/terrain.png"));
    renderColor4f(red, green, blue, 1.0f);

    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->addVertexWithUV(x, y + size, zLevel, u0, v1);
    tess->addVertexWithUV(x + size, y + size, zLevel, u1, v1);
    tess->addVertexWithUV(x + size, y, zLevel, u1, v0);
    tess->addVertexWithUV(x, y, zLevel, u0, v0);
    tess->draw();

    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline void drawWorldModeIconTile(Minecraft *mc, int_t gameType, bool hardcore,
                                  int_t x, int_t y, float_t zLevel,
                                  int_t size = 16)
{
    const WorldModeBlockSpec spec = worldModeBlockSpec(gameType, hardcore);
    drawBlockIconTile(mc, spec.block, spec.side, x, y, zLevel, size);
}
