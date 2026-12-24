#include "platform/GameSettingsBackend.h"

#include <algorithm>
#include "lwjgl/Keyboard.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/KeyBinding.h"
#include "platform/PlatformTuning.h"
#include "platform/world/ViewDistancePolicy.h"
#include "ps2/input/Ps2PadKeyCodes.h"

namespace
{
void migrateKey(KeyBinding* binding, int_t fallback)
{
	if (binding->keyCode < lwjgl::Keyboard::KEY_MAX)
		binding->keyCode = fallback;
}
}

void platformGameSettingsApplyLegacyCrafting(GameSettings& settings)
{
	if (settings.legacyCrafting)
	{
		settings.keyBindInventory->keyCode = PS2_KEY_TRIANGLE;
		if (settings.keyBindCrafting != nullptr)
			settings.keyBindCrafting->keyCode = PS2_KEY_SQUARE;
		settings.keyBindDrop->keyCode = PS2_KEY_CIRCLE;
	}
	else
	{
		settings.keyBindInventory->keyCode = PS2_KEY_SQUARE;
		if (settings.keyBindCrafting != nullptr)
			settings.keyBindCrafting->keyCode = 0;
		settings.keyBindDrop->keyCode = PS2_KEY_CIRCLE;
	}
}

void platformGameSettingsInitialize(GameSettings& settings)
{
	settings.keyBindForward->keyCode = PS2_KEY_DPAD_UP;
	settings.keyBindLeft->keyCode = PS2_KEY_DPAD_LEFT;
	settings.keyBindBack->keyCode = PS2_KEY_DPAD_DOWN;
	settings.keyBindRight->keyCode = PS2_KEY_DPAD_RIGHT;
	settings.keyBindJump->keyCode = PS2_KEY_CROSS;
	settings.keyBindSneak->keyCode = PS2_KEY_L3;
	settings.toggleShift = true;
	platformGameSettingsApplyLegacyCrafting(settings);
}

void platformGameSettingsResetControlBindings(GameSettings& settings)
{
	settings.keyBindForward->keyCode = PS2_KEY_DPAD_UP;
	settings.keyBindLeft->keyCode = PS2_KEY_DPAD_LEFT;
	settings.keyBindBack->keyCode = PS2_KEY_DPAD_DOWN;
	settings.keyBindRight->keyCode = PS2_KEY_DPAD_RIGHT;
	settings.keyBindJump->keyCode = PS2_KEY_CROSS;
	settings.keyBindSneak->keyCode = PS2_KEY_L3;
	settings.toggleShift = true;
	platformGameSettingsApplyLegacyCrafting(settings);
}

namespace
{
// The vanilla renderDistance key only carries four tiers while the PS2 ladder
// has six 16-block rungs (Ps2CoreTuning.h), so the two spaces are bridged by
// distance band: 3 = Tiny (<= 32 blocks), 2 = Short (<= 64), 1 = Normal
// (<= 128; the ladder tops out at 96). The mirror keeps the vanilla meaning the
// rest of the engine reads (fog colour blend, sky pass, cloud ceiling), while
// the fine value carries the actual selection: it is what the Render Distance
// slider and platform/world/ViewDistancePolicy.h read back, and the ladder
// itself is where the renderer, the fog edge and the resident chunk window
// come from.
constexpr int_t PS2_MIRROR_TINY = 3;
constexpr int_t PS2_MIRROR_SHORT = 2;
constexpr int_t PS2_MIRROR_NORMAL = 1;

// The band's canonical rung, used when a value only arrives as a tier (the
// vanilla viewDistance key in options.txt, or a tier step that has to be
// turned back into a distance).
int_t ps2FineForMirror(int_t renderDistance)
{
	if (renderDistance < PS2_MIRROR_NORMAL)
		renderDistance = PS2_MIRROR_NORMAL;
	if (renderDistance > PS2_MIRROR_TINY)
		renderDistance = PS2_MIRROR_TINY;
	// The vanilla table for each surviving tier: 3 -> 32 (Tiny), 2 -> 64
	// (Short), 1 -> 128 (Normal). The policy clamps the top two bands onto the
	// ladder's 96-block ceiling.
	return platformViewDistanceClampFine(32 << (3 - renderDistance));
}

int_t ps2MirrorForFine(int_t fineBlocks)
{
	const int_t fine = platformViewDistanceClampFine(fineBlocks);
	if (fine <= 32)
		return PS2_MIRROR_TINY;
	if (fine <= 64)
		return PS2_MIRROR_SHORT;
	return PS2_MIRROR_NORMAL;
}
}

int_t platformGameSettingsDefaultChunkUpdates() { return (int_t)PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME; }
int_t platformGameSettingsDefaultConnectedTextures() { return 3; }
int_t platformGameSettingsCycleRenderDistance(int_t current, int_t delta)
{
	// Six rungs share four tiers, so a tier cannot carry the selection back:
	// GameSettings::setOptionValue steps the fine distance itself on PS2 and
	// only derives the mirror afterwards. Kept consistent for any other
	// caller -- the tier is canonicalised onto the ladder and stepped one rung
	// toward the request, and vanilla counts tiers down as distance grows
	// (0 = Far .. 3 = Tiny), so +1 means nearer.
	const int_t step = platformViewDistanceFineStepBlocks();
	const int_t fine = ps2FineForMirror(current);
	return ps2MirrorForFine(fine - delta * step);
}
int_t platformGameSettingsClampRenderDistance(int_t value)
{
	return ps2MirrorForFine(ps2FineForMirror(value));
}
int_t platformGameSettingsClampFineRenderDistance(int_t value)
{
	return platformViewDistanceClampFine(value);
}
void platformGameSettingsUpdateRenderDistanceFromFine(int_t fineDistance, int_t& renderDistance)
{
	renderDistance = ps2MirrorForFine(fineDistance);
}
bool platformGameSettingsAnaglyphValue(bool, bool requested) { return requested; }
bool platformGameSettingsLoadOption(GameSettings&, const std::string&, const std::string&) { return false; }

void platformGameSettingsFinalizeLoad(GameSettings& settings)
{
	settings.ofChunkUpdates = std::max(settings.ofChunkUpdates, (int_t)PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME);
	migrateKey(settings.keyBindForward, PS2_KEY_DPAD_UP);
	migrateKey(settings.keyBindLeft, PS2_KEY_DPAD_LEFT);
	migrateKey(settings.keyBindBack, PS2_KEY_DPAD_DOWN);
	migrateKey(settings.keyBindRight, PS2_KEY_DPAD_RIGHT);
	migrateKey(settings.keyBindJump, PS2_KEY_CROSS);
	migrateKey(settings.keyBindSneak, PS2_KEY_L3);
	platformGameSettingsApplyLegacyCrafting(settings);
}

void platformGameSettingsSyncControllerBindings(const GameSettings&) {}
void platformGameSettingsAddKnownKeys(std::unordered_set<std::string>&) {}
void platformGameSettingsWriteOptions(const GameSettings&, std::ostream&) {}
