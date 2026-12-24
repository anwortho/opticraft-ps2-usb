#pragma once

#include "java/String.h"
#include "java/Type.h"
#include "ProtocolVersion.h"
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

class NBTTagCompound;

// One completed server-list poll, kept for the Server Information screen.
// This is session-only: it is intentionally not written to servers.dat.
struct ServerActivityEntry
{
	long_t timestamp;    // System::currentTimeMillis() when the poll finished
	long_t latency;      // milliseconds, or -1 when the server was unreachable
	jstring playerCount; // last known online/max text (may be empty)
};

// net.minecraft.src.ServerNBTStorage
class ServerNBTStorage
{
public:
	static constexpr std::size_t kMaxActivityEntries = 8;

	ServerNBTStorage(const jstring &name, const jstring &host,
	                 int_t version = ProtocolVersions::kAutoVersion);

	NBTTagCompound *getCompoundTag() const;
	static ServerNBTStorage *createServerNBTStorage(NBTTagCompound *tag);

	jstring name;
	jstring host;
	// Wire protocol to connect with (ProtocolVersions::kAutoVersion = follow
	// the global default, GameSettings::serverVersion). Persisted as the
	// "version" NBT tag in servers.dat; ids the build cannot speak stay raw
	// here and are clamped at join time (ProtocolVersions::resolveSupported)
	// so an options hand-edit never reaches Packet1Login.
	int_t version;
	// Runtime Auto-Detected protocol version cached from the most recent poll
	// (session-only, guarded by stateMutex).
	int_t detectedVersion = ProtocolVersions::kAutoVersion;
	jstring playerCount;
	jstring motd;
	long_t lag;
	bool polled;
	// Online names shared by a 1.8 status response (players.sample). Legacy
	// 0xFE pings only report counts, so this stays empty for those servers.
	// Session-only, bounded by the poller, and guarded by stateMutex.
	std::vector<jstring> playerNames;
	// Bumped whenever playerNames changes, so an open GuiPlayerList can tell
	// whether its snapshot is stale without copying the vector every frame.
	std::uint64_t playerNamesRevision = 0;
	// Oldest first, newest last; bounded by kMaxActivityEntries. Guarded by
	// stateMutex like the poll fields above.
	std::vector<ServerActivityEntry> activity;
#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
	// The console poll schedule (GuiSlotServer / ThreadPollServers): both
	// consoles poll their rows through one narrow pipe -- the IOP RPC
	// bridge there, the single soc:U session here -- so dead rows are
	// gated instead of re-claiming it forever (the 3DS re-arms on a
	// 5-second ladder, the PS2 attempts each row once per list).
	long_t nextPollTime;
	int_t pollRetryCount;
#endif
	mutable std::mutex stateMutex;
};
