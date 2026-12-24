#include "LegacyPlayerIndicator.h"

#ifdef PS2_PLATFORM

#include "net/minecraft/src/EntityPlayer.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/OpenGlHelper.h"
#include "net/minecraft/src/PlayerCapabilities.h"
#include "net/minecraft/src/Render.h"
#include "net/minecraft/src/RenderHelper.h"
#include "net/minecraft/src/RenderManager.h"
#include "LegacyHudLayout.h"
#include "platform/RenderAPI.h"

namespace
{
// Legacy turns the figure a little instead of facing straight ahead.
// Matches Wii Heritage's LegacyPlayerIndicator so both ports look identical.
constexpr float_t kDollTurnDegrees = 25.0f;
constexpr float_t kDollScale = 12.0f;
constexpr float_t kDollX = 31.0f;
constexpr float_t kDollY = 41.0f;
constexpr float_t kDollZ = 50.0f;
// Model head top above the translated feet; keeps the doll clear of the FPS
// and Position overlay boxes when either/both are enabled.
constexpr float_t kDollTopExtent = 23.5f;
constexpr float_t kDollOverlayGap = 3.0f;
}

void LegacyPlayerIndicator::render(Minecraft *mc, int_t screenWidth, int_t screenHeight)
{
    (void)screenWidth;
    (void)screenHeight;
    if (mc == nullptr || mc->gameSettings == nullptr)
        return;

    GameSettings *settings = mc->gameSettings;
    if (!settings->legacyUI || !settings->paperDoll)
        return;
    if (settings->hideGUI || mc->currentScreen != nullptr)
        return;
    if (mc->theWorld == nullptr || mc->isSplitScreenActive())
        return;

    EntityPlayer *player = mc->thePlayer;
    if (player == nullptr || RenderManager::instance == nullptr)
        return;

    // Same states as the Wii/PS3/LCE player indicator: flight, sneak, sprint
    // or riding. Staying hidden otherwise means the common walking case pays
    // nothing at all for this feature.
    if (!player->capabilities.isFlying && !player->isSneaking() && !player->isSprinting() &&
        player->ridingEntity == nullptr)
        return;

    // Full-bright lightmap input, matching the Wii implementation. The PS2 HUD
    // setup already cleared the depth buffer for this frame and no earlier HUD
    // draw touches the top-left corner, so we reuse that clear instead of
    // spending another full-frame depth clear per rendered doll.
    OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
    OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderDepthMask(true);
    renderEnable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::RescaleNormal);
    renderEnable(RenderCapability::ColorMaterial);

    // The FPS and coordinates overlays share the top-left corner. Keep the
    // doll at its Wii position by default, but slide it just below the active
    // overlay rows so any combination (FPS only, coordinates only, or both)
    // stays clear dynamically.
    float_t dollY = kDollY;
    const bool infoFps = settings->showFps && !settings->showDebugInfo;
    const bool infoCoords = settings->showCoordinates && !settings->showDebugInfo;
    const int_t overlayBottom = legacyHudInfoOverlayBottom(infoFps, infoCoords);
    if (overlayBottom > 0)
    {
        const float_t belowOverlay = static_cast<float_t>(overlayBottom) +
            kDollOverlayGap + kDollTopExtent;
        if (belowOverlay > dollY)
            dollY = belowOverlay;
    }

    renderPushMatrix();
    renderTranslate(kDollX, dollY, kDollZ); // feet of the figure, top left
    renderScale(-kDollScale, kDollScale, kDollScale);
    renderRotate(180.0f, 0.0f, 0.0f, 1.0f);

    const float_t savedYawOffset = player->renderYawOffset;
    const float_t savedYaw = player->rotationYaw;
    const float_t savedPitch = player->rotationPitch;
    const float_t savedHead = player->rotationYawHead;
    const float_t savedBrightness = player->entityBrightness;
    const float_t savedViewY = RenderManager::instance->playerViewY;

    // Same lighting recipe as the inventory's player preview: orient the item
    // lights before enabling them, then turn the figure back.
    renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
    RenderHelper::enableStandardItemLighting();
    renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
    renderRotate(kDollTurnDegrees, 0.0f, 1.0f, 0.0f);

    // The head follows where the player looks left/right (relative to their
    // body); it never tilts up or down.
    float_t headTurn = savedYaw - savedYawOffset;
    while (headTurn > 180.0f) headTurn -= 360.0f;
    while (headTurn < -180.0f) headTurn += 360.0f;
    if (headTurn > 50.0f) headTurn = 50.0f;
    if (headTurn < -50.0f) headTurn = -50.0f;
    player->renderYawOffset = 0.0f;
    player->rotationYaw = headTurn;
    player->rotationYawHead = headTurn;
    player->rotationPitch = 0.0f;
    player->entityBrightness = 1.0f;

    renderTranslate(0.0f, player->yOffset, 0.0f);
    RenderManager::instance->playerViewY = 180.0f;

    // Call RenderPlayer directly: this keeps skin, armor layers, held item and
    // all poses, while skipping shadow/fire work the HUD doll never needs.
    Render *renderer = RenderManager::instance->getEntityRenderObject(player);
    if (renderer != nullptr)
        renderer->doRender(player, 0.0, 0.0, 0.0, 0.0f, 1.0f);

    RenderManager::instance->playerViewY = savedViewY;
    player->entityBrightness = savedBrightness;
    player->renderYawOffset = savedYawOffset;
    player->rotationYaw = savedYaw;
    player->rotationPitch = savedPitch;
    player->rotationYawHead = savedHead;

    renderPopMatrix();
    RenderHelper::disableStandardItemLighting();
    renderDisable(RenderCapability::RescaleNormal);
    renderDisable(RenderCapability::DepthTest);
    renderDepthMask(false);
    // RenderLiving leaves the lightmap texture unit enabled with the last
    // entity's coordinates; turn it back off so the 2D HUD/hints after the doll
    // are not multiplied by a stale night/time lightmap sample.
    OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
    renderDisable(RenderCapability::Texture2D);
    OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
    renderEnable(RenderCapability::Texture2D);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

#else

void LegacyPlayerIndicator::render(Minecraft *mc, int_t screenWidth, int_t screenHeight)
{
    (void)mc;
    (void)screenWidth;
    (void)screenHeight;
}

#endif
