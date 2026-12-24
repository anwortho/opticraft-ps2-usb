#ifdef PS2_PLATFORM

#include "platform/Log.h"
#include "ps2/storage/save/Ps2SaveSetup.h"

#include "ps2/boot/Ps2BootRenderer.h"
#include "ps2/boot/SavesPromptPS2.h"
#include "ps2/storage/save/Ps2MemoryCard.h"
#include "ps2/storage/save/Ps2SaveStorage.h"
#include "ps2/storage/save/MassSavePS2.h"

#include <cstdio>

namespace Ps2SaveSetup
{

void selectStorage()
{
#ifdef PS2_PERF_HARNESS
    // The harness runs the read-only tutorial world from the pak and never
    // touches a memory card: no prompt, no mcman init, no save path.
    MC_LOG_INFO("save", "[PS2][perf] save prompt skipped; storage disabled\n");
    Ps2SaveStorage::setTarget(Ps2SaveStorage::Target::Disabled);
    return;
#endif

    MC_LOG_INFO("save", "[PS2] save location prompt...\n");
    const SaveLocation saveLocation = ps2_show_saves_prompt();
    MC_LOG_INFO("save", "[PS2] save loc: %d\n", static_cast<int>(saveLocation));

    bool mcUsable = false;
    if (saveLocation == SAVE_LOC_MC || saveLocation == SAVE_LOC_NONE)
    {
        MC_LOG_INFO("save", "[PS2] init memory card...\n");
        bool cardReady = Ps2MemoryCard::initialize();
        if (!cardReady)
            cardReady = Ps2MemoryCard::initialize();
        MC_LOG_DEBUG("ps2.boot", "[PS2] memory card init done (ready=%d)\n", cardReady ? 1 : 0);
        if (!cardReady && !Ps2MemoryCard::isFormatted() && saveLocation == SAVE_LOC_MC)
        {
            if (ps2_show_format_prompt() && ps2_do_format_mc())
                cardReady = Ps2MemoryCard::initialize();
        }
        mcUsable = cardReady || Ps2MemoryCard::isFormatted();
    }

    if (saveLocation == SAVE_LOC_MASS)
        Ps2SaveStorage::setTarget(Ps2SaveStorage::Target::MassStorage);
    else if (mcUsable || saveLocation == SAVE_LOC_MC)
        Ps2SaveStorage::setTarget(Ps2SaveStorage::Target::MemoryCard);
    else if (ps2_mass_connected())
        Ps2SaveStorage::setTarget(Ps2SaveStorage::Target::MassStorage);
    else
        Ps2SaveStorage::setTarget(Ps2SaveStorage::Target::Disabled);

    MC_LOG_INFO("save", "[PS2] save path: %s\n", Ps2SaveStorage::displayRoot());

    // The boot save/format UI is drawn with the same double-buffered gsKit
    // context used by the game.  Both framebuffers can therefore still contain
    // the last "SAVES & WORLDS" frame when we hand control to Minecraft.
    // If a later GUI operation changes/rebuilds render state before both buffers
    // have been repainted, gsKit can expose that stale buffer for a field and the
    // old prompt appears to flicker over the menu.
    //
    // Finish the boot UI by explicitly painting/presenting BOTH buffers black.
    // Do this once here, after all possible format prompts, rather than inside
    // each prompt so selecting an unformatted Memory Card does not introduce an
    // unnecessary black flash between the two boot screens.
    if (Ps2BootRenderer::ready())
    {
        Ps2BootRenderer::resetAlpha();
        Ps2BootRenderer::setAlphaBlend(false);
        for (int buffer = 0; buffer < 2; ++buffer)
        {
            Ps2BootRenderer::clear({0, 0, 0, 0x80});
            Ps2BootRenderer::present();
        }
    }
}

} // namespace Ps2SaveSetup

#endif // PS2_PLATFORM
