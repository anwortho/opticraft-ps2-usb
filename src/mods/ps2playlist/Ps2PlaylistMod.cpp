#ifdef PS2_PLATFORM

#include "mods/ps2playlist/Ps2PlaylistMod.h"

#include "Minecraft.h"
#include "mods/ps2playlist/GuiPs2Playlist.h"
#include "ps2/input/Ps2PadState.h"

Ps2PlaylistMod::Ps2PlaylistMod()
    : m_mc(nullptr)
    , m_enabled(true)
    , m_comboWasPressed(false)
{
}

void Ps2PlaylistMod::onInit(Minecraft *mc)
{
    m_mc = mc;
}

void Ps2PlaylistMod::onTick()
{
    if (m_mc == nullptr)
    {
        m_comboWasPressed = false;
        return;
    }

    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(0);
    const unsigned short chord = PS2_PAD_SELECT | PS2_PAD_L2 | PS2_PAD_R2;
    const bool combo = pad.connected && (pad.held & chord) == chord;

    if (m_enabled && combo && !m_comboWasPressed &&
        m_mc->theWorld != nullptr && m_mc->thePlayer != nullptr &&
        m_mc->currentScreen == nullptr && !m_mc->isPlayerScreenActive(0))
    {
        ps2SetMenuPad(0);
        ps2SetMenuOwnerPad(0);
        if (m_mc->isSplitScreenActive())
            m_mc->displayPlayerScreen(0, new GuiPs2Playlist(0));
        else
            m_mc->displayGuiScreen(new GuiPs2Playlist(0));
    }

    // Keep the latch through the screen so releasing the chord after closing
    // cannot immediately reopen the player.
    m_comboWasPressed = combo;
}

#endif // PS2_PLATFORM
