#if defined(PS2_PLATFORM)

#include "mods/oomtest/OomTestMod.h"

#include "Minecraft.h"
#include "java/System.h"
#include "net/minecraft/src/GuiIngame.h"
#include "ps2/input/Ps2PadState.h"
#include "ps2/system/Ps2Heap.h"

#include <cstddef>
#include <new>

namespace
{
constexpr unsigned short kCombo =
    static_cast<unsigned short>(PS2_PAD_L1 | PS2_PAD_R1 | PS2_PAD_SELECT);
constexpr long_t kHoldMs = 750;
// Larger than the EE's entire 32 MB heap, so malloc refuses it immediately.
constexpr std::size_t kImpossibleRequest = 256u * 1024u * 1024u;
} // namespace

OomTestMod::OomTestMod()
    : m_mc(nullptr)
    , m_enabled(true)
    , m_comboWasHeld(false)
    , m_comboStartMs(0)
{
}

void OomTestMod::onInit(Minecraft *mc)
{
    m_mc = mc;
}

void OomTestMod::onTick()
{
    if (!m_enabled || m_mc == nullptr || m_mc->theWorld == nullptr ||
        m_mc->thePlayer == nullptr)
    {
        m_comboWasHeld = false;
        m_comboStartMs = 0;
        return;
    }

    const Ps2PadSnapshot &pad0 = ps2PadGetSnapshot(0);
    const Ps2PadSnapshot &pad1 = ps2PadGetSnapshot(1);
    const bool comboHeld =
        (pad0.connected && (pad0.held & kCombo) == kCombo) ||
        (pad1.connected && (pad1.held & kCombo) == kCombo);
    if (!comboHeld)
    {
        m_comboWasHeld = false;
        m_comboStartMs = 0;
        return;
    }

    const long_t now = System::currentTimeMillis();
    if (!m_comboWasHeld)
    {
        m_comboWasHeld = true;
        m_comboStartMs = now;
        if (m_mc->ingameGUI != nullptr)
        {
            m_mc->ingameGUI->addChatMessage(
                "\xc2\xa7" "e[OOM Test] Combo detectado. Mantene 0.75 s.");
        }
        return;
    }
    if (now - m_comboStartMs < kHoldMs)
        return;

    triggerOom();
}

void OomTestMod::triggerOom()
{
    // Name the deliberate trigger in the first diagnostic line on
    // GuiErrorScreen. The request cannot fit in the 32 MB EE heap, so it
    // fails without consuming memory and follows the exact bad_alloc path a
    // real OOM uses.
    Ps2AllocSiteScope site("OOM test combo");
    void *impossible = ::operator new(kImpossibleRequest);
    ::operator delete(impossible);

    // The allocator should always throw for this request. Keep the handler
    // deterministic if a future heap implementation returns instead.
    throw std::bad_alloc();
}

#elif defined(WII_PLATFORM)

#include "mods/oomtest/OomTestMod.h"

#include "Minecraft.h"
#include "java/System.h"
#include "net/minecraft/src/GuiIngame.h"

#include <gccore.h>
#include <wiiuse/wpad.h>

#include "wii/input/WiiInputDebug.h"

#include <cstddef>
#include <cstdint>
#include <new>

namespace
{
constexpr long_t kHoldMs = 750;
// Larger than the Wii heap, so malloc refuses it immediately.
constexpr std::size_t kImpossibleRequest = 256u * 1024u * 1024u;

bool comboHeld()
{
    const WiiInputDebugState &pad = wiiInputDebugState();

    constexpr std::uint16_t kGameCubeCombo =
        static_cast<std::uint16_t>(PAD_TRIGGER_L | PAD_TRIGGER_R | PAD_TRIGGER_Z);
    constexpr std::uint32_t kClassicCombo =
        static_cast<std::uint32_t>(WPAD_CLASSIC_BUTTON_FULL_L |
                                   WPAD_CLASSIC_BUTTON_FULL_R |
                                   WPAD_CLASSIC_BUTTON_MINUS);
    constexpr std::uint32_t kWiimoteCombo =
        static_cast<std::uint32_t>(WPAD_BUTTON_1 | WPAD_BUTTON_2 |
                                   WPAD_BUTTON_MINUS);

    const bool gameCubeHeld = pad.gcConnected &&
        (pad.gcButtons & kGameCubeCombo) == kGameCubeCombo;
    const bool classicHeld = pad.wmConnected &&
        pad.expType == WPAD_EXP_CLASSIC &&
        (pad.wmButtons & kClassicCombo) == kClassicCombo;
    const bool wiimoteHeld = pad.wmConnected &&
        pad.expType != WPAD_EXP_CLASSIC &&
        (pad.wmButtons & kWiimoteCombo) == kWiimoteCombo;

    return gameCubeHeld || classicHeld || wiimoteHeld;
}
} // namespace

OomTestMod::OomTestMod()
    : m_mc(nullptr)
    , m_enabled(true)
    , m_comboWasHeld(false)
    , m_comboStartMs(0)
{
}

void OomTestMod::onInit(Minecraft *mc)
{
    m_mc = mc;
}

void OomTestMod::onTick()
{
    if (!m_enabled || m_mc == nullptr || m_mc->theWorld == nullptr ||
        m_mc->thePlayer == nullptr)
    {
        m_comboWasHeld = false;
        m_comboStartMs = 0;
        return;
    }

    if (!comboHeld())
    {
        m_comboWasHeld = false;
        m_comboStartMs = 0;
        return;
    }

    const long_t now = System::currentTimeMillis();
    if (!m_comboWasHeld)
    {
        m_comboWasHeld = true;
        m_comboStartMs = now;
        if (m_mc->ingameGUI != nullptr)
        {
            m_mc->ingameGUI->addChatMessage(
                "\xc2\xa7" "e[OOM Test] Combo detectado. Mantene 0.75 s.");
        }
        return;
    }
    if (now - m_comboStartMs < kHoldMs)
        return;

    triggerOom();
}

void OomTestMod::triggerOom()
{
    // The request cannot fit in the Wii heap, so it fails without consuming
    // memory and follows the exact bad_alloc path a real OOM uses.
    void *impossible = ::operator new(kImpossibleRequest);
    ::operator delete(impossible);

    // The allocator should always throw for this request. Keep the handler
    // deterministic if a future heap implementation returns instead.
    throw std::bad_alloc();
}

#endif // PS2_PLATFORM || WII_PLATFORM
