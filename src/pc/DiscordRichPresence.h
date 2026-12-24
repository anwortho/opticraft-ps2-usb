#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include "java/Type.h"
#include <string>

// PC-only Discord Rich Presence over the local Discord IPC socket.
//
// This is a from-scratch minimal IPC client (no vendored discord-rpc): it
// speaks the documented opcode/JSON framing directly to the Discord desktop
// client's named pipe (Windows) or Unix domain socket (Linux/macOS).
//
// Lifecycle:
//   - initialize()   reads the application id (compile-time define, then the
//                    OPTICRAFT_DISCORD_CLIENT_ID environment override).
//   - setEnabled()   is driven by GameSettings::discordRichPresence.
//   - setWorld()/clearWorld() are driven by Minecraft::changeWorld().
//   - tick()         is called once per game tick from Minecraft::runTick();
//                    it owns the (re)connect, handshake and update state
//                    machine on the game thread, so no worker thread races
//                    with teardown.
//   - shutdown()     is called from Minecraft::shutdownMinecraftApplet().
//
// Every entry point is safe to call when the feature is unavailable: with no
// application id configured the calls log once and no-op.
namespace DiscordRichPresence
{
    // True when a non-empty application id is available.
    bool isConfigured();

    // Reads the application id. Idempotent; called lazily by tick().
    void initialize();

    // User toggle (mirrors GameSettings::discordRichPresence).
    bool isEnabled();
    void setEnabled(bool enabled);

    // World/dimension context for the "details" line.
    // dimension follows the vanilla ids: 0=Overworld, -1=Nether, 1=The End.
    void setWorld(const std::string &worldName, int_t dimension);
    void clearWorld();

    // Per-tick service: connect/handshake/retry and flush presence changes.
    void tick();

    // Closes the IPC connection and clears the presence.
    void shutdown();

} // namespace DiscordRichPresence

#endif // PLATFORM_PC
