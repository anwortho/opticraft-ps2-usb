#include "client/WiiSplitScreen.h"

#ifdef WII_PLATFORM

#include <gccore.h>
#include <wiiuse/wpad.h>

#include "client/Minecraft.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldInfo.h"
#include "net/minecraft/src/NBTTagCompound.h"
#include "net/minecraft/src/WorldProvider.h"
#include "net/minecraft/src/Session.h"
#include "net/minecraft/src/MovementInputFromOptions.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/skin/SkinManager.h"
#include "net/minecraft/src/GuiInventory.h"
#include "net/minecraft/src/GuiContainerCreative.h"
#include "net/minecraft/src/GuiIngame.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/FoodStats.h"
#include "net/minecraft/src/ChunkCoordinates.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/StringTranslate.h"
#include "net/minecraft/src/MovingObjectPosition.h"

#include <cmath>

namespace WiiSplitScreen
{

static constexpr float SPLITSCREEN_MAX_DIST = 32.0f;
static Session s_sessionP2("Player 2", "");

static bool isSpanishLanguage()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);
}

// Read the raw libogc data for the second Wii Remote (Player 2). Unlike
// WiiRemote::poll() (which only services WPAD_CHAN_0 and runs the menu/debug/
// chat chord logic), Player 2's remote is read here directly so its buttons
// never collide with Player 1's input and never feed the shared synthetic
// keyboard queue.
static bool wiiPad2Snapshot(WPADData **outWd, u32 *outHeld, u32 *outExpType)
{
    WPADData *wd = WPAD_Data(WPAD_CHAN_1);
    if (wd == nullptr)
        return false;

    u32 expType = WPAD_EXP_NONE;
    if (WPAD_Probe(WPAD_CHAN_1, &expType) != WPAD_ERR_NONE)
        expType = WPAD_EXP_NONE;
    if (expType == WPAD_EXP_NONE)
        expType = (u32)wd->exp.type;

    if (outWd) *outWd = wd;
    if (outHeld) *outHeld = wd->btns_h;
    if (outExpType) *outExpType = expType;
    return wd->err == WPAD_ERR_NONE;
}

void joinPlayer2(Minecraft *mc)
{
    if (mc == nullptr || mc->theWorld == nullptr || mc->thePlayer == nullptr || mc->thePlayer2 != nullptr)
        return;

    if (mc->theWorld->multiplayerWorld)
        return;

    WorldInfo *worldInfo = mc->theWorld->getWorldInfo();
    if (worldInfo == nullptr || !worldInfo->isLimitedWorld())
    {
        if (mc->ingameGUI != nullptr)
        {
            if (isSpanishLanguage())
                mc->ingameGUI->addChatMessage("\xc2\xa7" "c[Pantalla Dividida] Solo disponible en mundos Antiguos (256x256).");
            else
                mc->ingameGUI->addChatMessage("\xc2\xa7" "c[Split-Screen] Only available in Old (256x256) worlds.");
        }
        return;
    }

    mc->thePlayerOne = mc->thePlayer;

    EntityPlayerSP *p2 = new EntityPlayerSP(mc, mc->theWorld, &s_sessionP2, mc->theWorld->worldProvider->worldType);
    delete p2->movementInput;
    // padPort 1 makes MovementInputFromOptions read the second Wii Remote
    // (stick movement, Nunchuk C/Z jump/sneak) instead of Player 1's keys.
    p2->movementInput = new MovementInputFromOptions(mc->gameSettings, 1);

    const std::string skinP2 = SkinManager::getPlayer2SkinTexture();
    if (!skinP2.empty())
    {
        p2->skinUrl = "";
        p2->setEntityTexture(skinP2);
    }

    bool loadedSavedData = false;
    if (mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr)
    {
        NBTTagCompound *p2Tag = mc->theWorld->getWorldInfo()->getPlayer2NBTTagCompound();
        if (p2Tag != nullptr)
        {
            p2->readFromNBT(p2Tag);
            loadedSavedData = true;
            if (!skinP2.empty())
            {
                p2->skinUrl = "";
                p2->setEntityTexture(skinP2);
            }
        }
    }

    if (!loadedSavedData)
    {
        p2->setLocationAndAngles(
            mc->thePlayer->posX + 1.0,
            mc->thePlayer->posY,
            mc->thePlayer->posZ + 1.0,
            mc->thePlayer->rotationYaw,
            mc->thePlayer->rotationPitch
        );
        p2->capabilities = mc->thePlayer->capabilities;
    }
    else
    {
        double dx = p2->posX - mc->thePlayer->posX;
        double dz = p2->posZ - mc->thePlayer->posZ;
        double distSq = dx * dx + dz * dz;
        if (p2->dimension != mc->thePlayer->dimension || distSq > (SPLITSCREEN_MAX_DIST * SPLITSCREEN_MAX_DIST))
        {
            p2->dimension = mc->thePlayer->dimension;
            p2->setLocationAndAngles(
                mc->thePlayer->posX + 1.0,
                mc->thePlayer->posY,
                mc->thePlayer->posZ + 1.0,
                mc->thePlayer->rotationYaw,
                mc->thePlayer->rotationPitch
            );
        }
    }

    mc->theWorld->spawnEntityInWorld(p2);

    mc->thePlayer2 = p2;
    mc->setSplitScreenActive(true);
    if (mc->gameSettings != nullptr)
        mc->gameSettings->thirdPersonView = 0;

    if (mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.levelup", 1.0f, 1.0f);

    if (mc->ingameGUI != nullptr)
    {
        if (isSpanishLanguage())
        {
            mc->ingameGUI->addChatMessage("\xc2\xa7" "a[P2] Jugador 2 conectado!");
            mc->ingameGUI->addChatMessage("\xc2\xa7" "b[P2] [+] Pausa | [1] Inventario");
        }
        else
        {
            mc->ingameGUI->addChatMessage("\xc2\xa7" "a[P2] Player 2 connected!");
            mc->ingameGUI->addChatMessage("\xc2\xa7" "b[P2] [+] Pause | [1] Inventory");
        }
    }
}

void leavePlayer2(Minecraft *mc)
{
    if (mc == nullptr)
        return;

    // 1. Close Player 2 screen first while player instance is still valid
    if (mc->getPlayerScreen(1) != nullptr)
        mc->closePlayerScreen(1);

    if (mc->thePlayer2 != nullptr)
    {
        if (mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr)
        {
            NBTTagCompound *p2Tag = new NBTTagCompound();
            mc->thePlayer2->writeToNBT(p2Tag);
            mc->theWorld->getWorldInfo()->setPlayer2NBTTagCompound(p2Tag);
        }
        if (mc->theWorld != nullptr)
            mc->theWorld->detachEntityForWorldChange(mc->thePlayer2);
        delete mc->thePlayer2;
        mc->thePlayer2 = nullptr;
    }
    delete mc->objectMouseOver2;
    mc->objectMouseOver2 = nullptr;

    if (mc->thePlayerOne != nullptr)
        mc->thePlayer = mc->thePlayerOne;

    mc->setSplitScreenActive(false);
    mc->setScreenOwnedByPlayer2(false);
}

void tick(Minecraft *mc)
{
    if (mc == nullptr)
        return;

    WPADData *wd2 = nullptr;
    u32 held = 0, expType = 0;
    if (!wiiPad2Snapshot(&wd2, &held, &expType))
        return;

    static u32 s_prevTickHeld = 0;
    const u32 tickPressed = held & ~s_prevTickHeld;
    const u32 pad2Released = s_prevTickHeld & ~held;
    s_prevTickHeld = held;

    if (mc->thePlayer2 == nullptr)
    {
        // [+] on the second remote joins Player 2 (Old/single-player world only).
        if ((tickPressed & WPAD_BUTTON_PLUS) && mc->theWorld != nullptr && !mc->theWorld->multiplayerWorld && mc->thePlayer != nullptr)
        {
            joinPlayer2(mc);
        }
        return;
    }

    EntityPlayerSP *p2 = mc->thePlayer2;

    // Auto-respawn if Player 2 is dead
    if (p2->isDead || p2->getHealth() <= 0)
    {
        if (mc->isPlayerScreenActive(1))
            mc->closePlayerScreen(1);

        p2->isDead = false;
        p2->deathTime = 0;
        p2->setHealth(20);
        if (p2->getFoodStats() != nullptr)
        {
            p2->getFoodStats()->setFoodLevel(20);
            p2->getFoodStats()->setFoodSaturationLevel(5.0f);
        }
        p2->clearActivePotions();
        if (mc->thePlayerOne != nullptr && !mc->thePlayerOne->isDead)
        {
            p2->setLocationAndAngles(
                mc->thePlayerOne->posX + 1.0,
                mc->thePlayerOne->posY,
                mc->thePlayerOne->posZ + 1.0,
                0.0f, 0.0f);
        }
        else if (mc->theWorld != nullptr)
        {
            ChunkCoordinates spawn = mc->theWorld->getSpawnPoint();
            p2->setLocationAndAngles(spawn.x + 0.5, spawn.y + 1.0, spawn.z + 0.5, 0.0f, 0.0f);
        }
        p2->motionX = 0.0;
        p2->motionY = 0.0;
        p2->motionZ = 0.0;
        return;
    }

    // Personal screen closing for Player 2: [1] closes it.
    if (mc->isPlayerScreenActive(1))
    {
        if (tickPressed & WPAD_BUTTON_1)
            mc->closePlayerScreen(1);
        return;
    }

    // [+] button: Pause menu (Player 2's own pause).
    if ((tickPressed & WPAD_BUTTON_PLUS) && mc->currentScreen == nullptr)
    {
        mc->setScreenOwnedByPlayer2(true);
        mc->displayInGameMenu();
        return;
    }

    // [1] button: Open P2 inventory independently.
    if (tickPressed & WPAD_BUTTON_1)
    {
        if (mc->currentScreen == nullptr && !mc->isPlayerScreenActive(1))
        {
            if (mc->playerController != nullptr && mc->playerController->isInCreativeMode())
                mc->displayPlayerScreen(1, GuiContainerCreative::create(p2));
            else
                mc->displayPlayerScreen(1, new GuiInventory(p2));
            return;
        }
    }

    // Hotbar selection and item dropping (only when no menu is open)
    if (p2->inventory != nullptr && mc->currentScreen == nullptr && !mc->isPlayerScreenActive(1))
    {
        if (tickPressed & WPAD_BUTTON_2)
            p2->inventory->currentItem = (p2->inventory->currentItem + 1) % 9;
        if (tickPressed & WPAD_BUTTON_LEFT)
            p2->inventory->currentItem = (p2->inventory->currentItem + 8) % 9;
        if (tickPressed & WPAD_BUTTON_DOWN)
            p2->dropOneItem();
    }

    // Skip world interaction while a menu is open
    if (mc->currentScreen != nullptr || mc->isPlayerScreenActive(1))
        return;

    // Build / Attack / Use actions for Player 2
    EntityPlayerSP *p1 = mc->thePlayer;
    MovingObjectPosition *hr1 = mc->objectMouseOver;

    mc->thePlayer = p2;
    mc->objectMouseOver = mc->objectMouseOver2;

    if (p2->isUsingItem())
    {
        if (!(held & WPAD_BUTTON_A))
        {
            if (mc->playerController != nullptr)
                mc->playerController->onStoppedUsingItem(p2);
        }
    }
    else
    {
        // [A] held = break blocks; [A] released = stop breaking.
        if (held & WPAD_BUTTON_A)
        {
            mc->clickMouse(0, true);
        }
        else if (pad2Released & WPAD_BUTTON_A)
        {
            if (mc->playerController != nullptr)
                mc->playerController->resetBlockRemoving();
        }

        // [B] press = use item / place block / interact.
        if (tickPressed & WPAD_BUTTON_B)
        {
            mc->clickMouse(1);
        }
    }

    if (mc->currentScreen != nullptr)
    {
        mc->setScreenOwnedByPlayer2(true);
        // Leave mc->thePlayer as p2 so the screen operates on Player 2!
        mc->objectMouseOver = hr1;
        return;
    }

    // Restore Player 1
    mc->thePlayer = p1;
    mc->objectMouseOver = hr1;
}

void postTick(Minecraft *mc)
{
    if (mc == nullptr || !mc->isSplitScreenActive() || mc->thePlayer2 == nullptr || mc->thePlayerOne == nullptr)
        return;

    EntityPlayerSP *p1 = mc->thePlayerOne;
    EntityPlayerSP *p2 = mc->thePlayer2;
    if (p1->isDead || p2->isDead)
        return;

    double dx = p2->posX - p1->posX;
    double dz = p2->posZ - p1->posZ;
    double distSq = dx * dx + dz * dz;
    if (distSq <= (SPLITSCREEN_MAX_DIST * SPLITSCREEN_MAX_DIST))
        return;

    double dist = std::sqrt(distSq);
    if (dist < 1e-4)
        return;

    double nx = dx / dist;
    double nz = dz / dist;

    // Decompose velocity into radial component along the tether vector.
    // p2Out: outward separating velocity of P2 moving away from P1 (> 0 means moving away)
    // p1Out: outward separating velocity of P1 moving away from P2 (> 0 means moving away)
    double p2Out = p2->motionX * nx + p2->motionZ * nz;
    double p1Out = -p1->motionX * nx - p1->motionZ * nz;

    // Only cancel separating motion. Tangential velocity (smooth sliding along perimeter)
    // and inward velocity (walking back towards the partner) are completely untouched!
    // This eliminates any sticking or "glue" feeling when hitting the tether boundary.
    if (p2Out > 0.0)
    {
        p2->motionX -= p2Out * nx;
        p2->motionZ -= p2Out * nz;
    }
    if (p1Out > 0.0)
    {
        p1->motionX += p1Out * nx;
        p1->motionZ += p1Out * nz;
    }

    // Clamp player positions smoothly onto the tether boundary perimeter.
    // Using setPosition() keeps the bounding box and physics in exact sync.
    if (p2Out >= p1Out)
    {
        p2->setPosition(p1->posX + nx * SPLITSCREEN_MAX_DIST, p2->posY, p1->posZ + nz * SPLITSCREEN_MAX_DIST);
    }
    else
    {
        p1->setPosition(p2->posX - nx * SPLITSCREEN_MAX_DIST, p1->posY, p2->posZ - nz * SPLITSCREEN_MAX_DIST);
    }
}

} // namespace WiiSplitScreen

#endif // WII_PLATFORM
