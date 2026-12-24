#include "RenderEndPortal.h"

#include "ActiveRenderInfo.h"
#include "EndPortalTexture.h"
#include "Tessellator.h"
#include "TileEntityEndPortal.h"
#include "TileEntityRenderer.h"
#include "java/Random.h"
#include "java/System.h"
#include "platform/RenderAPI.h"
#if PLATFORM_PC
#include "pc/render/PcRenderBackend.h"
#endif

#include <cmath>

#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(CTR_PLATFORM) && !defined(PLATFORM_PSP)
#include <glad/glad.h>
#endif

void RenderEndPortal::renderEndPortal(TileEntityEndPortal *, double x, double y, double z, float partialTick)
{
    (void)partialTick;
    if (tileEntityRenderer == nullptr)
        return;

    // The desktop path talks to glad directly; the consoles (3DS included)
    // share renderConsoleLayers() below, which goes through RenderAPI instead.
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(CTR_PLATFORM) && !defined(PLATFORM_PSP)
#if PLATFORM_PC
    if (pcRenderBackendIsDirect3D9() || pcRenderBackendIsSoftware())
    {
        renderConsoleLayers(x, y, z, partialTick);
        return;
    }
#endif
    const float playerX = static_cast<float>(tileEntityRenderer->playerX);
    const float playerY = static_cast<float>(tileEntityRenderer->playerY);
    const float playerZ = static_cast<float>(tileEntityRenderer->playerZ);
    const float portalY = 12.0f / 16.0f;
    Random random(31100LL);

    glDisable(GL_LIGHTING);

    for (int layer = 0; layer < 16; ++layer)
    {
        glPushMatrix();
        float depth = static_cast<float>(16 - layer);
        float textureScale = 1.0f / 16.0f;
        float brightness = 1.0f / (depth + 1.0f);

        if (layer == 0)
        {
            bindTextureByName("/misc/tunnel.png");
            brightness = 0.1f;
            depth = 65.0f;
            textureScale = 2.0f / 16.0f;
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else if (layer == 1)
        {
            bindTextureByName("/misc/particlefield.png");
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            textureScale = 0.5f;
        }

        const float relativeY = static_cast<float>(-(y + static_cast<double>(portalY)));
        const float eyeBottom = relativeY + ActiveRenderInfo::objectY;
        const float eyeTop = relativeY + depth + ActiveRenderInfo::objectY;
        float projectedY = eyeBottom / eyeTop;
        projectedY += static_cast<float>(y + static_cast<double>(portalY));
        glTranslatef(playerX, projectedY, playerZ);

        glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
        glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
        glTexGeni(GL_R, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
        glTexGeni(GL_Q, GL_TEXTURE_GEN_MODE, GL_EYE_LINEAR);

        const GLfloat planeS[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        const GLfloat planeT[4] = {0.0f, 0.0f, 1.0f, 0.0f};
        const GLfloat planeR[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        const GLfloat planeQ[4] = {0.0f, 1.0f, 0.0f, 0.0f};
        glTexGenfv(GL_S, GL_OBJECT_PLANE, planeS);
        glTexGenfv(GL_T, GL_OBJECT_PLANE, planeT);
        glTexGenfv(GL_R, GL_OBJECT_PLANE, planeR);
        glTexGenfv(GL_Q, GL_EYE_PLANE, planeQ);
        glEnable(GL_TEXTURE_GEN_S);
        glEnable(GL_TEXTURE_GEN_T);
        glEnable(GL_TEXTURE_GEN_R);
        glEnable(GL_TEXTURE_GEN_Q);
        glPopMatrix();

        glMatrixMode(GL_TEXTURE);
        glPushMatrix();
        glLoadIdentity();
        glTranslatef(0.0f, static_cast<float>(System::currentTimeMillis() % 700000LL) / 700000.0f, 0.0f);
        glScalef(textureScale, textureScale, textureScale);
        glTranslatef(0.5f, 0.5f, 0.0f);
        glRotatef(static_cast<float>(layer * layer * 4321 + layer * 9) * 2.0f, 0.0f, 0.0f, 1.0f);
        glTranslatef(-0.5f, -0.5f, 0.0f);
        glTranslatef(-playerX, -playerZ, -playerY);
        glTranslatef(ActiveRenderInfo::objectX * depth / eyeBottom,
                     ActiveRenderInfo::objectZ * depth / eyeBottom,
                     -playerY);

        Tessellator &tessellator = Tessellator::instance;
        tessellator.startDrawingQuads();
        float red = random.nextFloat() * 0.5f + 0.1f;
        float green = random.nextFloat() * 0.5f + 0.4f;
        float blue = random.nextFloat() * 0.5f + 0.5f;
        if (layer == 0)
            red = green = blue = 1.0f;
        tessellator.setColorRGBA_F(red * brightness, green * brightness, blue * brightness, 1.0f);
        tessellator.addVertex(x, y + static_cast<double>(portalY), z);
        tessellator.addVertex(x, y + static_cast<double>(portalY), z + 1.0);
        tessellator.addVertex(x + 1.0, y + static_cast<double>(portalY), z + 1.0);
        tessellator.addVertex(x + 1.0, y + static_cast<double>(portalY), z);
        tessellator.draw();

        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    }

    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_GEN_S);
    glDisable(GL_TEXTURE_GEN_T);
    glDisable(GL_TEXTURE_GEN_R);
    glDisable(GL_TEXTURE_GEN_Q);
    glEnable(GL_LIGHTING);
#else
    renderConsoleLayers(x, y, z, partialTick);
#endif
}

void RenderEndPortal::renderConsoleLayers(double x, double y, double z, float partialTick)
{
    (void)partialTick;
    const float portalY = 12.0f / 16.0f;
    const tess_coord_t renderX = static_cast<tess_coord_t>(x);
    const tess_coord_t renderZ = static_cast<tess_coord_t>(z);
    const tess_coord_t renderPortalY = static_cast<tess_coord_t>(y + static_cast<double>(portalY));
    const tess_coord_t renderX1 = renderX + static_cast<tess_coord_t>(1.0);
    const tess_coord_t renderZ1 = renderZ + static_cast<tess_coord_t>(1.0);
    const float time = static_cast<float>(System::currentTimeMillis() % 30000LL) / 30000.0f;
    // Offset the sampled star field per block so a 3x3 portal reads as one
    // continuous surface instead of nine copies of the same tile.
    const float baseU = time + static_cast<float>(x * 0.37 + z * 0.61);
    const float baseV = time * 0.65f + static_cast<float>(x * 0.13 + z * 0.29);
    const float glowU = 0.37f + time * 0.5f + static_cast<float>(x * 0.21 + z * 0.43);
    const float glowV = 0.63f + time * 0.2f + static_cast<float>(x * 0.17 + z * 0.31);
    const int endPortalTexture = EndPortalTexture::get();

    renderDisable(RenderCapability::Lighting);
    renderEnable(RenderCapability::Blend);

    if (endPortalTexture <= 0)
    {
        // Texture upload failed; keep the block readable as a dark portal
        // plane instead of leaving an invisible technical block.
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
        renderColor4f(0.04f, 0.02f, 0.10f, 1.0f);
        renderDisable(RenderCapability::Texture2D);
        Tessellator &fallback = Tessellator::instance;
        fallback.startDrawingQuads();
        fallback.addVertex(renderX, renderPortalY, renderZ);
        fallback.addVertex(renderX, renderPortalY, renderZ1);
        fallback.addVertex(renderX1, renderPortalY, renderZ1);
        fallback.addVertex(renderX1, renderPortalY, renderZ);
        fallback.draw();
        renderEnable(RenderCapability::Texture2D);
    }
    else
    {
        // Opaque near-black teal field. The star texture is added on top so
        // its black background does not hide the field.
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
        renderColor4f(0.012f, 0.038f, 0.070f, 1.0f);
        renderDisable(RenderCapability::Texture2D);
        {
            Tessellator &field = Tessellator::instance;
            field.startDrawingQuads();
            field.addVertex(renderX, renderPortalY, renderZ);
            field.addVertex(renderX, renderPortalY, renderZ1);
            field.addVertex(renderX1, renderPortalY, renderZ1);
            field.addVertex(renderX1, renderPortalY, renderZ);
            field.draw();
        }
        renderEnable(RenderCapability::Texture2D);

        renderBindTexture(endPortalTexture);
        renderBlendFunc(RenderBlendFactor::One, RenderBlendFactor::One);

        // Main 26.3 star layer.
        renderColor4f(0.85f, 0.92f, 1.0f, 1.0f);
        {
            Tessellator &base = Tessellator::instance;
            base.startDrawingQuads();
            base.addVertexWithUV(renderX, renderPortalY, renderZ, baseU, baseV);
            base.addVertexWithUV(renderX, renderPortalY, renderZ1, baseU, 1.0f + baseV);
            base.addVertexWithUV(renderX1, renderPortalY, renderZ1, 1.0f + baseU, 1.0f + baseV);
            base.addVertexWithUV(renderX1, renderPortalY, renderZ, 1.0f + baseU, baseV);
            base.draw();
        }

        // A second additive pass gives the starfield the subtle layered depth
        // of the modern portal without the old tunnel/particlefield noise.
        renderColor4f(0.20f, 0.35f, 0.60f, 1.0f);
        {
            Tessellator &glow = Tessellator::instance;
            glow.startDrawingQuads();
            glow.addVertexWithUV(renderX, renderPortalY, renderZ, glowU, glowV);
            glow.addVertexWithUV(renderX, renderPortalY, renderZ1, glowU, 1.0f + glowV);
            glow.addVertexWithUV(renderX1, renderPortalY, renderZ1, 1.0f + glowU, 1.0f + glowV);
            glow.addVertexWithUV(renderX1, renderPortalY, renderZ, 1.0f + glowU, glowV);
            glow.draw();
        }
    }

    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Blend);
    renderEnable(RenderCapability::Lighting);
}

void RenderEndPortal::renderTileEntityAt(TileEntity *tileentity, double x, double y, double z, float partialTick)
{
    renderEndPortal(static_cast<TileEntityEndPortal *>(tileentity), x, y, z, partialTick);
}
