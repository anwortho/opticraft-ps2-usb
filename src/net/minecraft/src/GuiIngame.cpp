#include "net/minecraft/src/UiStrings.h"
#include "GuiIngame.h"
#include <cstring>
#include "mods/ModManager.h"
#include "platform/PlatformTuning.h"
#include "platform/Profiler.h"
#if defined(CTR_PLATFORM)
#include "platform/TouchHudLayout.h"
#include "mods/reiminimap/ReiMinimap.h"
#include "MovingObjectPosition.h"
#include "pc/lwjgl/Mouse.h"
#include "legacy/LegacyCraftingScreen.h"
#endif
#include "java/String.h"
#include "java/Arithmetic.h"
#include "ScaledResolution.h"
#include "EntityRenderer.h"
#include "OpenGlHelper.h"
#include "EntityPlayerSP.h"
#include "GuiPlayerInfo.h"
#include "NetClientHandler.h"
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
#include "NetworkManager.h"
#endif
#include "EntityClientPlayerMP.h"
#include "InventoryPlayer.h"
#include "GameSettings.h"
#include "KeyBinding.h"
#include "ItemStack.h"
#include "Block.h"
#include "BlockPortal.h"
#include "RenderEngine.h"
#include "PlayerController.h"
#include "Material.h"
#include "WorldInfo.h"
#include "WorldClient.h"
#include "Potion.h"
#include "FoodStats.h"
#include "RenderHelper.h"
#include "RenderItem.h"
#include "RenderDragon.h"
#include "EntityDragon.h"
#include "FontRenderer.h"
#include "MathHelper.h"
#include "GuiChat.h"
#include "GuiContainer.h"
#include "ChatLine.h"
#include "ChatClickData.h"
#include "Tessellator.h"
#include "StringTranslate.h"
#include "Minecraft.h"
#include "legacy/LegacyControlTooltipHud.h"
#include "legacy/LegacyPlayerIndicator.h"
#include "legacy/LegacyTipHud.h"
#include "legacy/LegacyHudLayout.h"
#include "legacy/LegacyInterfaceSettings.h"
#include "legacy/LegacyCraftingScreen.h"
#if PLATFORM_PC_LEGACY || defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
#include "pc/render/PcLegacyHudCachePolicy.h"
#endif
#if defined(PS2_PLATFORM)
#include "ps2/render/Ps2Draw2D.h"
#include "ps2/system/Ps2Perf.h"
#endif
#if PLATFORM_PC_LEGACY
#include "GLAllocation.h"
#include "pc/tuning/PcLegacyTuning.h"
#endif
#include "java/Random.h"
#include "java/System.h"
#include "java/Runtime.h"
#include "platform/RenderAPI.h"
#include "platform/Input.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
#include <cpuid.h>
#endif
#endif
#if defined(__linux__)
#include <fstream>
#endif


namespace
{
	void appendTexturedModalRect(Tessellator &tessellator, float_t zLevel,
								 int_t x, int_t y, int_t texX, int_t texY, int_t w, int_t h)
	{
		constexpr float_t textureScale = 1.0f / 256.0f;
		tessellator.addVertexWithUV(x, y + h, zLevel,
									static_cast<float_t>(texX) * textureScale,
									static_cast<float_t>(texY + h) * textureScale);
		tessellator.addVertexWithUV(x + w, y + h, zLevel,
									static_cast<float_t>(texX + w) * textureScale,
									static_cast<float_t>(texY + h) * textureScale);
		tessellator.addVertexWithUV(x + w, y, zLevel,
									static_cast<float_t>(texX + w) * textureScale,
									static_cast<float_t>(texY) * textureScale);
		tessellator.addVertexWithUV(x, y, zLevel,
									static_cast<float_t>(texX) * textureScale,
									static_cast<float_t>(texY) * textureScale);
	}

	// Shared Wii/LCE HUD transform: scale about the hotbar's bottom centre and
	// stretch horizontally by 185/182 around the screen centre. Keeping the
	// pivot on (sw / 2, hudHeight) means the same matrix works for 4:3 and 16:9.
	void beginLegacyHudTransform(int_t sw, int_t hudHeight)
	{
		const float_t hudScale = LegacyInterfaceSettings::hudScale();
		renderPushMatrix();
		renderTranslate(static_cast<float_t>(sw) * 0.5f, static_cast<float_t>(hudHeight), 0.0f);
		renderScale(hudScale, hudScale, 1.0f);
		renderTranslate(-static_cast<float_t>(sw) * 0.5f, -static_cast<float_t>(hudHeight), 0.0f);
		renderTranslate(static_cast<float_t>(sw) * 0.5f, 0.0f, 0.0f);
		renderScale(legacyHudStretchX(), 1.0f, 1.0f);
		renderTranslate(-static_cast<float_t>(sw) * 0.5f, 0.0f, 0.0f);
	}

	void endLegacyHudTransform()
	{
		renderPopMatrix();
	}

	#if PLATFORM_PC_LEGACY || defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
	PcLegacyHudStatusState makeHudStatusState(Minecraft *mc)
	{
		PcLegacyHudStatusState state{};
		state.health = mc->thePlayer->health;
		state.prevHealth = mc->thePlayer->prevHealth;
		state.armor = mc->thePlayer->getPlayerArmorValue();
		FoodStats *foodStats = mc->thePlayer->getFoodStats();
		state.foodLevel = foodStats != nullptr ? foodStats->getFoodLevel() : 20;
		state.saturationPositive = foodStats == nullptr || foodStats->getSaturationLevel() > 0.0f;
		state.air = mc->thePlayer->getAir();
		state.underwater = mc->thePlayer->isInsideOfMaterial(Material::water);
		state.poisoned = mc->thePlayer->isPotionActive(Potion::poison);
		state.hungry = mc->thePlayer->isPotionActive(Potion::hunger);
		state.hardcore = mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr &&
		mc->theWorld->getWorldInfo()->isHardcoreModeEnabled();
		state.flashHearts = (mc->thePlayer->heartsLife / 3) % 2 == 1 && mc->thePlayer->heartsLife >= 10;
		state.regeneration = mc->thePlayer->isPotionActive(Potion::regeneration);
		state.xpCap = mc->thePlayer->xpBarCap();
		state.xpFilled = state.xpCap > 0 ? static_cast<int_t>(mc->thePlayer->experience * 183.0f) : 0;
		return state;
	}
	#endif

	void resetOverlayGLState()
	{
#if PLATFORM_PC
		// Gui::drawRect()/FontRenderer talk to whichever texture unit happens to
		// be active. Always normalize it to the default unit before touching
		// GUI state; the software backend tracks this per unit just like GL.
		OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
#endif
		renderMatrixMode(RenderMatrixMode::Texture);
		renderLoadIdentity();
		renderMatrixMode(RenderMatrixMode::ModelView);

		renderDisable(RenderCapability::Lighting);
		renderDisable(RenderCapability::Fog);
		renderDisable(RenderCapability::CullFace);
		renderDisable(RenderCapability::RescaleNormal);

		renderEnable(RenderCapability::Texture2D);
		renderEnable(RenderCapability::AlphaTest);
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

		renderDisable(RenderCapability::DepthTest);
		renderDepthMask(false);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}

	void finishOverlayGLState()
	{
#if PLATFORM_PC
		OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
#endif
		#if defined(PS2_PLATFORM)
		ps2_draw_2d_flush_pending();
		#endif
		renderMatrixMode(RenderMatrixMode::Texture);
		renderLoadIdentity();
		renderMatrixMode(RenderMatrixMode::ModelView);

		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		renderEnable(RenderCapability::Texture2D);
		renderEnable(RenderCapability::AlphaTest);
		renderDisable(RenderCapability::Blend);
		renderDepthFunc(RenderCompare::LessEqual);
		renderDepthMask(true);
		renderEnable(RenderCapability::DepthTest);
	}
}

// ─── F3 debug overlay: modular boxes ─────────────────────────────────────────

constexpr int_t kDebugLineSpacing = 10;
constexpr int_t kDebugPadX = 4;
constexpr int_t kDebugPadY = 3;
constexpr int_t kDebugBoxGap = 2;
// Extra space between a titled box's title and its first content line.
constexpr int_t kDebugTitleGap = 3;
// Translucent black backing behind each box's text (same 0x70 alpha as the
// standalone fpsValue box in renderFpsOverlay).
constexpr int_t kDebugBoxColor = 0x70101010;
constexpr int_t kDebugTextColor = 0xffffff;
// Box titles get a slightly darker backing strip than the box body.
constexpr int_t kDebugTitleBoxColor = 0x80101010;

struct DebugBox
{
	std::string title;
	std::vector<std::string> lines;
};

struct PlacedDebugBox
{
	DebugBox box;
	int_t x = 0;
	int_t y = 0;
	int_t w = 0;
	int_t h = 0;
};

std::string trimSpaces(const std::string &s)
{
	std::size_t begin = 0;
	while (begin < s.size() && s[begin] == ' ') ++begin;
	std::size_t end = s.size();
	while (end > begin && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) --end;
	return s.substr(begin, end - begin);
}

// mc->debug is "N fps, M chunk updates".
int_t fpsNumberFromDebugString(std::string s)
{
	const std::size_t comma = s.find(',');
	if (comma != std::string::npos) s.resize(comma);
	const std::size_t suffix = s.find(" fps");
	if (suffix != std::string::npos) s.resize(suffix);
	if (s.empty()) return 0;
	return (int_t)std::atoi(s.c_str());
}

int_t chunkUpdatesFromDebugString(const std::string &s)
{
	const std::size_t comma = s.find(',');
	if (comma == std::string::npos) return 0;
	std::size_t i = comma + 1;
	while (i < s.size() && s[i] == ' ') ++i;
	return (int_t)std::atoi(s.c_str() + i);
}

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
void cpuidLeaf(unsigned int leaf, unsigned int out[4])
{
#if defined(_MSC_VER)
	int regs[4] = {};
	__cpuidex(regs, (int)leaf, 0);
	out[0] = (unsigned int)regs[0];
	out[1] = (unsigned int)regs[1];
	out[2] = (unsigned int)regs[2];
	out[3] = (unsigned int)regs[3];
#elif defined(__GNUC__) || defined(__clang__)
	__cpuid_count(leaf, 0u, out[0], out[1], out[2], out[3]);
#else
	out[0] = out[1] = out[2] = out[3] = 0u;
#endif
}

// CPUID leaves 0x80000002..0x80000004 return a 48-byte brand string.
std::string cpuidBrandString()
{
	unsigned int maxExtended = 0;
	{
		unsigned int regs[4] = {};
		cpuidLeaf(0x80000000u, regs);
		maxExtended = regs[0];
	}
	if (maxExtended < 0x80000004u) return std::string();

	char brand[49];
	std::memset(brand, 0, sizeof(brand));
	for (unsigned int i = 0; i < 3u; ++i)
	{
		unsigned int regs[4] = {};
		cpuidLeaf(0x80000002u + i, regs);
		std::memcpy(brand + i * 16u, regs, 16u);
	}
	brand[48] = '\0';
	return trimSpaces(brand);
}
#endif

#if defined(__linux__)
std::string linuxCpuModelName()
{
	std::ifstream in("/proc/cpuinfo");
	std::string line;
	while (std::getline(in, line))
	{
		const std::size_t colon = line.find(':');
		if (colon == std::string::npos) continue;
		const std::string key = trimSpaces(line.substr(0, colon));
		if (key == "model name" || key == "Model Name" || key == "cpu model")
			return trimSpaces(line.substr(colon + 1));
	}
	return std::string();
}
#endif

std::string debugCpuName()
{
	std::string name;
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
	name = cpuidBrandString();
#endif
#if defined(__linux__)
	if (name.empty()) name = linuxCpuModelName();
#endif
	if (name.empty()) name = "Unknown";
	return name;
}

std::string debugGpuName()
{
	const unsigned char *gpu = renderGetString(RenderStringQuery::Renderer);
	std::string name = gpu != nullptr ? reinterpret_cast<const char *>(gpu) : "";
	name = trimSpaces(name);
	if (name.empty()) name = "Unknown";
	return name;
}

// Split a flat "Key: value Key: value" debug string into one list entry per
// key/value pair (or per standalone token), so wide info renders as a column
// instead of a single block-wide line.
std::vector<std::string> splitDebugList(const std::string &s)
{
	std::vector<std::string> tokens;
	std::size_t i = 0;
	while (i < s.size())
	{
		while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
		const std::size_t start = i;
		while (i < s.size() && s[i] != ' ' && s[i] != '\t' && s[i] != '\n' && s[i] != '\r') ++i;
		if (i > start) tokens.push_back(s.substr(start, i - start));
	}

	std::vector<std::string> lines;
	std::string current;
	bool needsValue = false;
	for (std::size_t t = 0; t < tokens.size(); ++t)
	{
		const std::string &token = tokens[t];
		const bool isKey = token[token.size() - 1] == ':';
		if (isKey)
		{
			if (!current.empty()) lines.push_back(current);
			current = token;
			needsValue = true;
		}
		else if (needsValue)
		{
			current += " " + token;
			needsValue = false;
		}
		else
		{
			if (!current.empty()) lines.push_back(current);
			current = token;
			needsValue = false;
		}
	}
	if (!current.empty()) lines.push_back(current);
	return lines;
}

int_t measureDebugBoxWidth(FontRenderer *fr, const DebugBox &box)
{
	int_t w = box.title.empty() ? 0 : fr->getStringWidth(box.title);
	for (std::size_t i = 0; i < box.lines.size(); ++i)
	{
		const int_t lineW = fr->getStringWidth(box.lines[i]);
		if (lineW > w) w = lineW;
	}
	return w + kDebugPadX * 2;
}

int_t measureDebugBoxHeight(const DebugBox &box)
{
	const int_t lineCount = (box.title.empty() ? 0 : 1) + (int_t)box.lines.size();
	const int_t titleGap = box.title.empty() ? 0 : kDebugTitleGap;
	return lineCount * kDebugLineSpacing + kDebugPadY * 2 + titleGap;
}

// Background first; caller draws text in a separate batch afterwards so rects
// never interleave with glyphs inside a shared text batch.
void drawDebugBoxBackground(int_t x, int_t y, int_t w, int_t h)
{
	Gui::drawRect(x, y, x + w, y + h, kDebugBoxColor);
}

void drawDebugBoxText(FontRenderer *fr, const PlacedDebugBox &placed)
{
	int_t textY = placed.y + kDebugPadY;
	if (!placed.box.title.empty())
	{
		fr->drawStringWithShadow(placed.box.title, placed.x + kDebugPadX, textY, kDebugTextColor);
		textY += kDebugLineSpacing + kDebugTitleGap;
	}
	for (std::size_t i = 0; i < placed.box.lines.size(); ++i)
	{
		fr->drawStringWithShadow(placed.box.lines[i], placed.x + kDebugPadX, textY, kDebugTextColor);
		textY += kDebugLineSpacing;
	}
}

// HSB to RGB helper (Java Color.HSBtoRGB equivalent)
static int_t hsbToRgb(float_t hue, float_t sat, float_t bri)
{
	float_t r = bri, g = bri, b = bri;
	if (sat != 0.0f)
	{
		float_t h = (hue - std::floor(hue)) * 6.0f;
		float_t f = h - std::floor(h);
		float_t p = bri * (1.0f - sat);
		float_t q = bri * (1.0f - sat * f);
		float_t t = bri * (1.0f - (sat * (1.0f - f)));
		switch ((int)h)
		{
			case 0: r = bri; g = t;   b = p;   break;
			case 1: r = q;   g = bri; b = p;   break;
			case 2: r = p;   g = bri; b = t;   break;
			case 3: r = p;   g = q;   b = bri; break;
			case 4: r = t;   g = p;   b = bri; break;
			case 5: r = bri; g = p;   b = q;   break;
		}
	}
	int_t ri = (int_t)(r * 255.0f + 0.5f);
	int_t gi = (int_t)(g * 255.0f + 0.5f);
	int_t bi = (int_t)(b * 255.0f + 0.5f);
	return 0xff000000 | (ri << 16) | (gi << 8) | bi;
}

#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
struct Ps2HudCache
{
	RenderStaticMesh hotbar;
	RenderStaticMesh crosshair;
	RenderStaticMesh status;
	int_t hotbarWidth = -1;
	int_t hotbarHeight = -1;
	int_t hotbarItem = -1;
	int_t crosshairWidth = -1;
	int_t crosshairHeight = -1;
	int_t statusWidth = -1;
	int_t statusHeight = -1;
	bool hotbarValid = false;
	bool crosshairValid = false;
	bool statusValid = false;
	unsigned long long statusSignature = 0;
};
#endif

RenderItem *GuiIngame::itemRenderer = new RenderItem();

GuiIngame::GuiIngame(Minecraft *minecraft)
: mc(minecraft)
, rand(new Random())
, field_933_a("")
, updateCounter(0)
, recordPlaying("")
, recordPlayingUpFor(0)
, field_22065_l(false)
, chatScroll(0)
, isScrolled(false)
#if PLATFORM_PC_LEGACY
, pcLegacyHudDisplayLists(0)
, pcLegacyHudWidth(-1)
, pcLegacyHudHeight(-1)
, pcLegacyHotbarItem(-1)
, pcLegacyHotbarValid(false)
, pcLegacyCrosshairValid(false)
, pcLegacyStatusValid(false)
, pcLegacyStatusSignature(0)
#endif
#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
, ps2HudCache(new Ps2HudCache())
#endif
, damageGuiPartialTime(0.0f)
, prevVignetteBrightness(1.0f)
{
	#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
	renderStaticMeshCreate(ps2HudCache->hotbar);
	renderStaticMeshCreate(ps2HudCache->crosshair);
	renderStaticMeshCreate(ps2HudCache->status);
	#endif
}

GuiIngame::~GuiIngame()
{
	#if PLATFORM_PC_LEGACY
	if (pcLegacyHudDisplayLists != 0)
	{
		GLAllocation::deleteDisplayLists(pcLegacyHudDisplayLists);
		pcLegacyHudDisplayLists = 0;
	}
	#endif
	#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
	if (ps2HudCache != nullptr)
	{
		renderStaticMeshDestroy(ps2HudCache->hotbar);
		renderStaticMeshDestroy(ps2HudCache->crosshair);
		renderStaticMeshDestroy(ps2HudCache->status);
		delete ps2HudCache;
		ps2HudCache = nullptr;
	}
	#endif
	#if defined(CTR_PLATFORM)
	if (ctrHotbarListBase != 0)
	{
		renderDeleteDisplayLists(ctrHotbarListBase, 9);
		ctrHotbarListBase = 0;
	}
	#endif
	clearChatMessages();
	delete rand;
	rand = nullptr;
}

void GuiIngame::renderFpsOverlay(FontRenderer *fontRenderer)
{
	if (fontRenderer == nullptr || mc == nullptr)
		return;

	std::string fpsValue = mc->debug;
	const std::size_t comma = fpsValue.find(',');
	if (comma != std::string::npos)
		fpsValue.resize(comma);
	const std::size_t suffix = fpsValue.find(" fps");
	if (suffix != std::string::npos)
		fpsValue.resize(suffix);
	if (fpsValue.empty())
		fpsValue = "0";
	const std::string fpsLine = "FPS: " + fpsValue;

	// Safe-area geometry lives in LegacyHudLayout.h so the Paper Doll can move
	// below whichever FPS/coordinates overlay lines are active.
	const int_t boxW = fontRenderer->getStringWidth(fpsLine) + legacyHudInfoPadX * 2;
	const int_t boxH = legacyHudInfoBoxHeight;

	drawRect(legacyHudInfoSafeX, legacyHudInfoSafeY,
		legacyHudInfoSafeX + boxW, legacyHudInfoSafeY + boxH, 0x70101010);

	#ifdef PS2_PLATFORM
	fontRenderer->drawString(fpsLine, legacyHudInfoSafeX + legacyHudInfoPadX,
		legacyHudInfoSafeY + legacyHudInfoPadY, 0xffffff);
	#else
	// One batch for shadow+glyphs (a no-op on display-list backends):
	// drawStringWithShadow submits two draws per line otherwise.
	fontRenderer->beginTextBatch();
	fontRenderer->drawStringWithShadow(fpsLine, legacyHudInfoSafeX + legacyHudInfoPadX,
		legacyHudInfoSafeY + legacyHudInfoPadY, 0xffffff);
	fontRenderer->endTextBatch();
	#endif
}


void GuiIngame::renderCoordinatesOverlay(FontRenderer *fontRenderer)
{
	if (fontRenderer == nullptr || mc == nullptr || mc->thePlayer == nullptr)
		return;

	int_t startY = legacyHudInfoSafeY;
	if (mc->gameSettings != nullptr && mc->gameSettings->showFps)
		startY += legacyHudInfoRowStep;

	const int_t posX = MathHelper::floor_double(mc->thePlayer->posX);
	const int_t posY = MathHelper::floor_double(mc->thePlayer->posY);
	const int_t posZ = MathHelper::floor_double(mc->thePlayer->posZ);

	const std::string posStr = "Position: " + std::to_string(posX) + ", "
	+ std::to_string(posY) + ", "
	+ std::to_string(posZ);

	const int_t textWidth = fontRenderer->getStringWidth(posStr);
	const int_t boxW = textWidth + legacyHudInfoPadX * 2;
	const int_t boxH = legacyHudInfoBoxHeight;

	drawRect(legacyHudInfoSafeX, startY,
		legacyHudInfoSafeX + boxW, startY + boxH, 0x70101010);

	#ifdef PS2_PLATFORM
	fontRenderer->drawString(posStr, legacyHudInfoSafeX + legacyHudInfoPadX,
		startY + legacyHudInfoPadY, 0xffffff);
	#else
	fontRenderer->beginTextBatch();
	fontRenderer->drawStringWithShadow(posStr, legacyHudInfoSafeX + legacyHudInfoPadX,
		startY + legacyHudInfoPadY, 0xffffff);
	fontRenderer->endTextBatch();
	#endif
}

void GuiIngame::renderDebugOverlay(FontRenderer *fontRenderer, int_t screenWidth)
{
	renderPushMatrix();
	if (Minecraft::hasPaidCheckTime > 0LL)
		renderTranslate(0.0f, 32.0f, 0.0f);

		// [FIX WII / ISSUE #9] Margen de seguridad contra Overscan en el menú F3 para Nintendo Wii.
	// Se desplaza la columna izquierda a 12px y el margen derecho a 12px para evitar recortes en la TV.
	#if defined(WII_PLATFORM)
	constexpr int_t safeLeft = 12;
	constexpr int_t safeTop = 10;
	constexpr int_t safeRightMargin = 12;
	#else
	constexpr int_t safeLeft = 2;
	constexpr int_t safeTop = 2;
	constexpr int_t safeRightMargin = 2;
	#endif

	// ── Modular box layout ────────────────────────────────────────────────
	// FPS box sits at the top-left; a left column carries Position / Chunk Generation
	// / Chunk Rendering; a right column carries Version / Memory /
	// Performance Impactors / System Specs / Usage. Every box gets its own

	const std::string debugStr = mc->debug;
	const int_t fpsCount = fpsNumberFromDebugString(debugStr);
	const int_t chunkUpdates = chunkUpdatesFromDebugString(debugStr);

	// ── FPS (top) ──
	DebugBox fpsBox;
	fpsBox.lines.push_back("FPS: " + std::to_string(fpsCount));

	// ── Left column ──
	std::vector<DebugBox> leftColumn;
	{
		DebugBox position;
		position.title = "Position";
		const double px = mc->thePlayer->posX;
		const double py = mc->thePlayer->posY;
		const double pz = mc->thePlayer->posZ;
		const int_t bx = MathHelper::floor_double(px);
		const int_t by = MathHelper::floor_double(py);
		const int_t bz = MathHelper::floor_double(pz);
		char line[160];
		std::snprintf(line, sizeof(line), "XYZ: %.3f / %.3f / %.3f", px, py, pz);
		position.lines.push_back(line);
		std::snprintf(line, sizeof(line), "Block: %d %d %d", bx, by, bz);
		position.lines.push_back(line);
		// Floor division matching Java Math.floorDiv (C++ truncates toward zero).
		const auto floorDiv = [](int_t v, int_t d) {
			int_t q = v / d;
			if (v % d != 0 && ((v < 0) != (d < 0))) --q;
			return q;
		};
		const int_t cx = floorDiv(bx, 16);
		const int_t cy = floorDiv(by, 16);
		const int_t cz = floorDiv(bz, 16);
		const int_t rx = ((bx % 16) + 16) % 16;
		const int_t ry = ((by % 16) + 16) % 16;
		const int_t rz = ((bz % 16) + 16) % 16;
		std::snprintf(line, sizeof(line), "Chunk: %d %d %d in [%d %d %d]", cx, cy, cz, rx, ry, rz);
		position.lines.push_back(line);
		const int_t facing = MathHelper::floor_float((mc->thePlayer->rotationYaw * 4.0f) / 360.0f + 0.5f) & 3;
		const char *facingName = facing == 0 ? "south" : facing == 1 ? "west" : facing == 2 ? "north" : "east";
		position.lines.push_back(std::string("Facing: ") + facingName + " (f: " + std::to_string(facing) + ")");
		leftColumn.push_back(position);
	}
	{
		DebugBox chunkGeneration;
		chunkGeneration.title = "Chunk Generation";
		// One list entry per key/value pair, not a single block-wide line.
		{
			const std::vector<std::string> entries = splitDebugList(mc->getDebugLine3());
			if (entries.empty())
				chunkGeneration.lines.push_back(mc->getDebugLine3());
			for (std::size_t i = 0; i < entries.size(); ++i)
				chunkGeneration.lines.push_back(entries[i]);
		}
		leftColumn.push_back(chunkGeneration);
	}
	{
		DebugBox chunkRendering;
		chunkRendering.title = "Chunk Rendering";
		chunkRendering.lines.push_back(mc->getDebugLine1());
		leftColumn.push_back(chunkRendering);
	}

	// ── Right column ──
	std::vector<DebugBox> rightColumn;
	{
		// Version and general info: "OptiCraft" and nothing else.
		DebugBox version;
		version.lines.push_back("OptiCraft Heritage");
		rightColumn.push_back(version);
	}
	{
		DebugBox memory;
		memory.title = "Memory";
		Runtime &runtime = Runtime::getRuntime();
		long_t maxMemory = runtime.maxMemory();
		long_t totalMemory = runtime.totalMemory();
		long_t freeMemory = runtime.freeMemory();
		long_t usedMemory = totalMemory - freeMemory;
		const long_t usedPct = maxMemory > 0 ? (usedMemory * 100LL) / maxMemory : 0;
		const long_t allocatedPct = maxMemory > 0 ? (totalMemory * 100LL) / maxMemory : 0;
		memory.lines.push_back(uiText("Used memory: ") + std::to_string(usedPct) + "% ("
			+ std::to_string(usedMemory / 1024LL / 1024LL) + uiText("MB) of ")
			+ std::to_string(maxMemory / 1024LL / 1024LL) + "MB");
		memory.lines.push_back(uiText("Allocated memory: ") + std::to_string(allocatedPct) + "% ("
			+ std::to_string(totalMemory / 1024LL / 1024LL) + "MB)");
		rightColumn.push_back(memory);
	}
	{
		DebugBox performance;
		performance.title = "Performance Impactors";
		performance.lines.push_back(mc->getDebugLine2());
		performance.lines.push_back(mc->getDebugLine4());
		performance.lines.push_back("Chunk updates: " + std::to_string(chunkUpdates));
		#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
		performance.lines.push_back(platformInputDebugLine());
#if defined(PS2_PLATFORM)
		{
			float tickMs = 0.0f, renderMs = 0.0f, displayMs = 0.0f, lightMs = 0.0f;
			if (ps2_perf_snapshot(&tickMs, &renderMs, &displayMs, &lightMs))
			{
				char perfLine[128];
				std::snprintf(perfLine, sizeof(perfLine),
							  "Tick:%.1fms Render:%.1fms Light:%.1fms Display:%.1fms",
							  tickMs, renderMs, lightMs, displayMs);
				performance.lines.push_back(perfLine);
			}
		}
#endif
		// The NET/TCP readout is the 3DS multiplayer's first diagnostic: rd/wr
		// must both stay 1 (a 0 is a dead network thread -- see NetworkManager's
		// entry points), and q growing while tx stalls means the writer is being
		// starved. The 3DS was left out of this block while its net stack was
		// bring-up; the 2026-09-28 starvation bug is why it must not be.
		WorldClient *multiplayerWorld = dynamic_cast<WorldClient *>(mc->theWorld);
		if (multiplayerWorld != nullptr)
		{
			char multiplayerLine[160];
			std::snprintf(multiplayerLine, sizeof(multiplayerLine),
						  "MP cache:%zu %zuKB ev:%lu pr:%lu pend:%zu E:%zu/%zu/%zu ep:%lu",
					multiplayerWorld->getDeferredChunkCount(),
						  multiplayerWorld->getDeferredChunkBytes() / 1024u,
						  (unsigned long)multiplayerWorld->getDeferredChunkEvictions(),
						  (unsigned long)multiplayerWorld->getDeferredChunkPromotions(),
						  multiplayerWorld->getDeferredPromotionPendingCount(),
						  multiplayerWorld->getPendingEntitySpawnCount(),
						  multiplayerWorld->getKnownEntityCount(),
						  multiplayerWorld->getLoadedEntityList().size(),
						  (unsigned long)multiplayerWorld->getDeferredEntityChunkPromotions());
			performance.lines.push_back(multiplayerLine);

			EntityClientPlayerMP *multiplayerPlayer = dynamic_cast<EntityClientPlayerMP *>(mc->thePlayer);
			NetClientHandler *handler = multiplayerPlayer != nullptr ? multiplayerPlayer->sendQueue : nullptr;
			NetworkManager *networkManager = handler != nullptr ? handler->getNetworkManager() : nullptr;
			if (handler != nullptr && networkManager != nullptr)
			{
				char packetLine[112];
				std::snprintf(packetLine, sizeof(packetLine),
							  "NET 50+:%lu 50-:%lu 51:%lu q:%zu/%zuKB rxE:%u",
					 handler->getPreChunkLoadCount(),
							  handler->getPreChunkUnloadCount(),
							  handler->getMapChunkCount(),
							  networkManager->getReadQueuePacketCount(),
							  networkManager->getReadQueueByteLength() / 1024u,
							  networkManager->getReceivedEntityPacketCount());
				performance.lines.push_back(packetLine);

				char socketLine[112];
				std::snprintf(socketLine, sizeof(socketLine),
							  "TCP rx:%zuKB tx:%zuKB rd:%d wr:%d",
					 networkManager->getSocketReceivedByteCount() / 1024u,
							  networkManager->getSocketSentByteCount() / 1024u,
							  networkManager->isReadThreadActive() ? 1 : 0,
							  networkManager->isWriteThreadActive() ? 1 : 0);
				performance.lines.push_back(socketLine);
			}
		}
		#endif
		rightColumn.push_back(performance);
	}
	{
		DebugBox systemSpecs;
		systemSpecs.title = "System Specs";
#if defined(PS2_PLATFORM)
		systemSpecs.lines.push_back("EE: Emotion Engine (R5900) @ 294 MHz");
		systemSpecs.lines.push_back("GS: Graphics Synthesizer @ 147 MHz");
		systemSpecs.lines.push_back("RAM: 32 MB RDRAM, VRAM: 4 MB");
#else
		systemSpecs.lines.push_back(uiText("CPU: ") + debugCpuName());
		systemSpecs.lines.push_back("GPU: " + debugGpuName());
#endif
		char resolutionLine[64];
		std::snprintf(resolutionLine, sizeof(resolutionLine), "%d x %d", mc->displayWidth, mc->displayHeight);
		systemSpecs.lines.push_back(std::string(uiText("Resolution: ")) + resolutionLine);
		rightColumn.push_back(systemSpecs);
	}
	{
		DebugBox usage;
		usage.title = "Usage";
#if defined(PS2_PLATFORM)
		usage.lines.push_back("EE: " + std::to_string((int_t)(mc->cpuUsagePercent + 0.5f)) + "%");
		usage.lines.push_back("GS: " + std::to_string((int_t)(mc->gpuUsagePercent + 0.5f)) + "%");
#else
		usage.lines.push_back(uiText("CPU: ") + std::to_string((int_t)(mc->cpuUsagePercent + 0.5f)) + "%");
		usage.lines.push_back("GPU: " + std::to_string((int_t)(mc->gpuUsagePercent + 0.5f)) + "%");
#endif
		rightColumn.push_back(usage);
	}

	// ── Placement ─────────────────────────────────────────────────────────
	std::vector<PlacedDebugBox> placed;
	placed.reserve(1u + leftColumn.size() + rightColumn.size());

	const int_t fpsW = measureDebugBoxWidth(fontRenderer, fpsBox);
	const int_t fpsH = measureDebugBoxHeight(fpsBox);
	{
		PlacedDebugBox p;
		p.box = fpsBox;
		p.w = fpsW;
		p.h = fpsH;
		// FPS box sits at the top-left.
		p.x = safeLeft;
		p.y = safeTop;
		placed.push_back(p);
	}
	const int_t columnTop = safeTop + fpsH + kDebugBoxGap;

	int_t leftY = columnTop;
	for (std::size_t i = 0; i < leftColumn.size(); ++i)
	{
		PlacedDebugBox p;
		p.box = leftColumn[i];
		p.x = safeLeft;
		p.y = leftY;
		p.w = measureDebugBoxWidth(fontRenderer, p.box);
		p.h = measureDebugBoxHeight(p.box);
		leftY += p.h + kDebugBoxGap;
		placed.push_back(p);
	}

	int_t rightY = columnTop;
	for (std::size_t i = 0; i < rightColumn.size(); ++i)
	{
		PlacedDebugBox p;
		p.box = rightColumn[i];
		p.w = measureDebugBoxWidth(fontRenderer, p.box);
		p.h = measureDebugBoxHeight(p.box);
		p.x = screenWidth - safeRightMargin - p.w;
		if (p.x < safeLeft) p.x = safeLeft;
		p.y = rightY;
		rightY += p.h + kDebugBoxGap;
		placed.push_back(p);
	}

	// Pass 1: box backgrounds, then darker title strips on top.
	for (std::size_t i = 0; i < placed.size(); ++i)
		drawDebugBoxBackground(placed[i].x, placed[i].y, placed[i].w, placed[i].h);
	for (std::size_t i = 0; i < placed.size(); ++i)
	{
		if (!placed[i].box.title.empty())
		{
			Gui::drawRect(placed[i].x, placed[i].y,
						  placed[i].x + placed[i].w, placed[i].y + kDebugPadY + kDebugLineSpacing,
						  kDebugTitleBoxColor);
		}
	}

	// Pass 2: text, one shared batch.
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	fontRenderer->beginTextBatch();
	for (std::size_t i = 0; i < placed.size(); ++i)
		drawDebugBoxText(fontRenderer, placed[i]);
	fontRenderer->endTextBatch();
	renderPopMatrix();
}

void GuiIngame::renderBossHealth()
{
	EntityDragon* dragon = RenderDragon::entityDragon;
	if (dragon == nullptr)
		return;

	RenderDragon::entityDragon = nullptr;
	FontRenderer* fontRenderer = mc->fontRenderer;
	ScaledResolution resolution(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	const int_t screenWidth = resolution.getScaledWidth();
	constexpr int_t barWidth = 182;
	const int_t x = screenWidth / 2 - barWidth / 2;
	const int_t maxHealth = dragon->getMaxHealth();
	const int_t filled = maxHealth > 0
	? static_cast<int_t>(static_cast<float>(dragon->func_41010_ax()) / static_cast<float>(maxHealth) * static_cast<float>(barWidth + 1))
	: 0;
	constexpr int_t y = 12;

	drawTexturedModalRect(x, y, 0, 74, barWidth, 5);
	// [FIX WII] Se eliminó la segunda llamada duplicada idéntica 'drawTexturedModalRect(x, y, 0, 74, barWidth, 5);' para evitar sobrecarga y emisión de vértices redundantes en el Tessellator.
	if (filled > 0)
		drawTexturedModalRect(x, y, 0, 79, filled, 5);

	const std::string name = uiText("Boss health");
	fontRenderer->drawStringWithShadow(name, screenWidth / 2 - fontRenderer->getStringWidth(name) / 2, y - 10, 0xff00ff);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
}

void GuiIngame::renderPlayerStatusHudGeometry(int_t sw, int_t sh, Tessellator *captureTessellator)
{
	#if defined(CTR_PLATFORM)
	// The whole status cluster emits into ONE batch on this platform: the
	// old code did startDrawingQuads()/draw() around every single icon,
	// which is ~60 individual backend submits per frame on the uncached
	// path -- and in capture mode each start reset the record, so a cached
	// static mesh kept only the last icon. Emission now appends; the
	// direct caller opens/closes the batch here, the static-mesh callers
	// own theirs.
	Tessellator *const ctrStatusBatch = captureTessellator != nullptr ? captureTessellator : &Tessellator::instance;
	const bool ctrOwnsBatch = captureTessellator == nullptr;
	if (ctrOwnsBatch)
		ctrStatusBatch->startDrawingQuads();
	#endif
	auto emitRect = [&](int_t x, int_t y, int_t texX, int_t texY, int_t w, int_t h)
	{
		if (captureTessellator != nullptr)
		{
			appendTexturedModalRect(*captureTessellator, zLevel, x, y, texX, texY, w, h);
			return;
		}
		drawTexturedModalRect(x, y, texX, texY, w, h);
	};

	#if defined(CTR_PLATFORM)
	// The status glyphs draw larger on this platform: the 9 px icons scaled
	// to 14 px with the vanilla UVs, appended to the batch above (the
	// uncached path has icons.png bound by the caller).
	auto emitIcon = [&](int_t x, int_t y, int_t texX, int_t texY)
	{
		constexpr float INV = 1.0f / 256.0f;
		const float u0 = static_cast<float_t>(texX) * INV;
		const float v0 = static_cast<float_t>(texY) * INV;
		const float u1 = u0 + 9.0f * INV;
		const float v1 = v0 + 9.0f * INV;
		ctrStatusBatch->setColorOpaque_I(0xffffff);
		ctrStatusBatch->addVertexWithUV(x, y + 14.0f, zLevel, u0, v1);
		ctrStatusBatch->addVertexWithUV(x + 14.0f, y + 14.0f, zLevel, u1, v1);
		ctrStatusBatch->addVertexWithUV(x + 14.0f, y, zLevel, u1, v0);
		ctrStatusBatch->addVertexWithUV(x, y, zLevel, u0, v0);
	};
	constexpr int_t ICON_PITCH = 14;
	#else
	auto emitIcon = [&](int_t x, int_t y, int_t texX, int_t texY)
	{
		emitRect(x, y, texX, texY, 9, 9);
	};
	constexpr int_t ICON_PITCH = 8;
	#endif

	bool flashHearts = (mc->thePlayer->heartsLife / 3) % 2 == 1;
	if (mc->thePlayer->heartsLife < 10)
		flashHearts = false;
	const int_t health = mc->thePlayer->health;
	const int_t prevHealth = mc->thePlayer->prevHealth;
	const int_t seed = JavaArithmetic::intFromBits(static_cast<uint_t>(updateCounter) * 0x4c627u);
	rand->setSeed(static_cast<long_t>(seed));
	const int_t left = sw / 2 - 91;
	const int_t right = sw / 2 + 91;
	#if defined(CTR_PLATFORM)
	// Dual-screen gameplay, take three (owner calls): the XP strip runs
	// across the very top of the panel at full width; the hearts sit just
	// under it on the LEFT and the food bar just under it on the RIGHT,
	// both drawn ~30% larger (12 px glyphs from the 9 px source); armor
	// rides under the hearts, air bubbles under the food. The XP number
	// keeps the centre of that icon row. The hotbar lives on the touch
	// panel.
	const int_t xpY = 0;
	const int_t heartsLeft = 4;
	const int_t foodRight = sw - 4;
	const int_t healthY = 12;
	const int_t foodY = 12;
	const int_t armorLeft = 4;
	const int_t armorY = healthY + 16;
	const int_t airLeft = sw - 4;
	const int_t airY = foodY + 16;
	(void)left;
	(void)right;
	#else
	const int_t heartsLeft = left;
	const int_t foodRight = right;
	const int_t armorLeft = left;
	const int_t airLeft = right;
	const int_t xpY = sh - 32 + 3;
	const int_t healthY = sh - 39;
	const int_t foodY = healthY;
	const int_t armorY = healthY - 10;
	const int_t airY = armorY;
	#endif
	const int_t xpCap = mc->thePlayer->xpBarCap();
	if (xpCap > 0)
	{
		#if defined(CTR_PLATFORM)
		// Full-width strip: the 182 px bar texture stretched across the
		// whole top edge and thickened to 8 px; the fill keeps its
		// proportional UVs. Appended to the shared status batch.
		constexpr float INV = 1.0f / 256.0f;
		const int_t fillW = static_cast<int_t>(mc->thePlayer->experience * static_cast<float_t>(sw));
		const float fillU = mc->thePlayer->experience * 182.0f * INV;
		ctrStatusBatch->setColorOpaque_I(0xffffff);
		ctrStatusBatch->addVertexWithUV(0, xpY + 8, zLevel, 0.0f, 69.0f * INV);
		ctrStatusBatch->addVertexWithUV(sw, xpY + 8, zLevel, 182.0f * INV, 69.0f * INV);
		ctrStatusBatch->addVertexWithUV(sw, xpY, zLevel, 182.0f * INV, 64.0f * INV);
		ctrStatusBatch->addVertexWithUV(0, xpY, zLevel, 0.0f, 64.0f * INV);
		if (fillW > 0)
		{
			ctrStatusBatch->addVertexWithUV(0, xpY + 8, zLevel, 0.0f, 74.0f * INV);
			ctrStatusBatch->addVertexWithUV(fillW, xpY + 8, zLevel, fillU, 74.0f * INV);
			ctrStatusBatch->addVertexWithUV(fillW, xpY, zLevel, fillU, 69.0f * INV);
			ctrStatusBatch->addVertexWithUV(0, xpY, zLevel, 0.0f, 69.0f * INV);
		}
		#else
		constexpr int_t XP_BAR_WIDTH = 182;
		const int_t filled = static_cast<int_t>(mc->thePlayer->experience * static_cast<float_t>(XP_BAR_WIDTH + 1));
		emitRect(left, xpY, 0, 64, XP_BAR_WIDTH, 5);
		if (filled > 0)
			emitRect(left, xpY, 0, 69, filled, 5);
		#endif
	}
	const int_t armor = mc->thePlayer->getPlayerArmorValue();
	const int_t regenerationHeart = mc->thePlayer->isPotionActive(Potion::regeneration) ? updateCounter % 25 : -1;
	const bool hardcore = mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr
	&& mc->theWorld->getWorldInfo()->isHardcoreModeEnabled();

	for (int_t index = 0; index < 10; ++index)
	{
		if (armor > 0)
		{
			const int_t armorX = armorLeft + index * ICON_PITCH;
			if (index * 2 + 1 < armor)  emitIcon(armorX, armorY, 34, 9);
			if (index * 2 + 1 == armor) emitIcon(armorX, armorY, 25, 9);
			if (index * 2 + 1 > armor)  emitIcon(armorX, armorY, 16, 9);
		}

		int_t heartTextureX = 16;
		if (mc->thePlayer->isPotionActive(Potion::poison))
			heartTextureX += 36;
		const int_t flash = flashHearts ? 1 : 0;
		const int_t hx = heartsLeft + index * ICON_PITCH;
		int_t hy = healthY;
		if (health <= 4)
			hy += rand->nextInt(2);
		if (index == regenerationHeart)
			hy -= 2;
		const int_t hardcoreRow = hardcore ? 5 : 0;

		emitIcon(hx, hy, 16 + flash * 9, 9 * hardcoreRow);
		if (flashHearts)
		{
			if (index * 2 + 1 < prevHealth)  emitIcon(hx, hy, heartTextureX + 54, 9 * hardcoreRow);
			if (index * 2 + 1 == prevHealth) emitIcon(hx, hy, heartTextureX + 63, 9 * hardcoreRow);
		}
		if (index * 2 + 1 < health)  emitIcon(hx, hy, heartTextureX + 36, 9 * hardcoreRow);
		if (index * 2 + 1 == health) emitIcon(hx, hy, heartTextureX + 45, 9 * hardcoreRow);
	}

	FoodStats *foodStats = mc->thePlayer->getFoodStats();
	const int_t foodLevel = foodStats != nullptr ? foodStats->getFoodLevel() : 20;
	const float_t saturation = foodStats != nullptr ? foodStats->getSaturationLevel() : 5.0f;
	for (int_t index = 0; index < 10; ++index)
	{
		int_t fy = foodY;
		int_t foodTextureX = 16;
		int_t backgroundOffset = 0;
		if (mc->thePlayer->isPotionActive(Potion::hunger))
		{
			foodTextureX += 36;
			backgroundOffset = 13;
		}
		if (saturation <= 0.0f && updateCounter % (foodLevel * 3 + 1) == 0)
			fy = foodY + (rand->nextInt(3) - 1);
		const int_t fx = foodRight - index * ICON_PITCH - ICON_PITCH;
		emitIcon(fx, fy, 16 + backgroundOffset * 9, 27);
		if (index * 2 + 1 < foodLevel)  emitIcon(fx, fy, foodTextureX + 36, 27);
		if (index * 2 + 1 == foodLevel) emitIcon(fx, fy, foodTextureX + 45, 27);
	}

	if (mc->thePlayer->isInsideOfMaterial(Material::water))
	{
		const int_t air = mc->thePlayer->getAir();
		const int_t full = JavaArithmetic::floatToInt(std::ceil((static_cast<float_t>(air - 2) * 10.0f) / 300.0f));
		const int_t empty = JavaArithmetic::floatToInt(std::ceil((static_cast<float_t>(air) * 10.0f) / 300.0f)) - full;
		for (int_t index = 0; index < full + empty; ++index)
		{
			const int_t ax = airLeft - index * ICON_PITCH - ICON_PITCH;
			if (index < full)
				emitIcon(ax, airY, 16, 18);
			else
				emitIcon(ax, airY, 25, 18);
		}
	}
	#if defined(CTR_PLATFORM)
	if (ctrOwnsBatch)
		ctrStatusBatch->draw();
	#endif
}

void GuiIngame::renderPlayerStatusHudUncached(int_t sw, int_t sh)
{
	// The status bars sample /gui/icons.png, but nothing else in the frame
	// guarantees that bind: the crosshair block that owns it sits inside
	// "if (!showDebug)" and is skipped while any GuiScreen is open, and the
	// boss bar only re-binds when a boss is actually on screen. The
	// hotbar's gui.png used to leak through instead, so opening the pause
	// menu or the inventory drew hearts and food from the wrong atlas --
	// garbled bars, hidden behind the menu on a single screen but in plain
	// sight once the menus moved to the 3DS bottom panel. Bind here so
	// every caller (direct, display list, static-mesh fallback) is covered.
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderPlayerStatusHudGeometry(sw, sh, nullptr);
}

#if PLATFORM_PC_LEGACY
void GuiIngame::pcLegacyEnsureHudCacheLists(int_t sw, int_t sh)
{
	#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	if (pcLegacyHudDisplayLists == 0)
		pcLegacyHudDisplayLists = GLAllocation::generateDisplayLists(3);

	if (pcLegacyHudWidth != sw || pcLegacyHudHeight != sh)
	{
		pcLegacyHudWidth = sw;
		pcLegacyHudHeight = sh;
		pcLegacyHotbarValid = false;
		pcLegacyCrosshairValid = false;
		pcLegacyStatusValid = false;
	}
	#else
	(void)sw;
	(void)sh;
	#endif
}

void GuiIngame::pcLegacyRenderHotbarFrame(int_t sw, int_t sh, int_t currentItem)
{
	#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	pcLegacyEnsureHudCacheLists(sw, sh);
	if (pcLegacyHudDisplayLists != 0)
	{
		if (!pcLegacyHotbarValid || pcLegacyHotbarItem != currentItem)
		{
			pcLegacyHotbarItem = currentItem;
			renderBeginDisplayList(pcLegacyHudDisplayLists);
			zLevel = -90.0f;
			drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
			drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
			renderEndDisplayList();
			pcLegacyHotbarValid = true;
		}
		renderCallDisplayList(pcLegacyHudDisplayLists);
		return;
	}
	#endif
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
	drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
}

void GuiIngame::pcLegacyRenderCrosshair(int_t sw, int_t sh)
{
	#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	pcLegacyEnsureHudCacheLists(sw, sh);
	if (pcLegacyHudDisplayLists != 0)
	{
		if (!pcLegacyCrosshairValid)
		{
			renderBeginDisplayList(pcLegacyHudDisplayLists + 1);
			drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
			renderEndDisplayList();
			pcLegacyCrosshairValid = true;
		}
		renderCallDisplayList(pcLegacyHudDisplayLists + 1);
		return;
	}
	#endif
	drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
}

void GuiIngame::pcLegacyRenderPlayerStatusHud(int_t sw, int_t sh)
{
	#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	const PcLegacyHudStatusState state = makeHudStatusState(mc);

	if (pcLegacyCanCacheHudStatus(state))
	{
		pcLegacyEnsureHudCacheLists(sw, sh);
		const unsigned long long signature = static_cast<unsigned long long>(pcLegacyHudStatusSignature(state));
		if (pcLegacyHudDisplayLists != 0)
		{
			if (!pcLegacyStatusValid || pcLegacyStatusSignature != signature)
			{
				pcLegacyStatusSignature = signature;
				renderBeginDisplayList(pcLegacyHudDisplayLists + 2);
				renderPlayerStatusHudUncached(sw, sh);
				renderEndDisplayList();
				pcLegacyStatusValid = true;
			}
			renderCallDisplayList(pcLegacyHudDisplayLists + 2);
			return;
		}
	}
	else
	{
		pcLegacyStatusValid = false;
	}
	#endif
	renderPlayerStatusHudUncached(sw, sh);
}
#endif

void GuiIngame::drawLegacyHotbarFrame(int_t sw, int_t sh, int_t currentItem)
{
	const int_t x = sw / 2 - 91;
	const int_t y = sh - 22;
	zLevel = -90.0f;

	// The border/frame is fully opaque. Drawing it in strips around the slot
	// interiors keeps the 1-bit-alpha PS2 texture path from turning the
	// golden-brown slot fill opaque; the interiors get an explicit vertex
	// alpha instead, so the world shows through like the PS3 Legacy bar.
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	drawTexturedModalRect(x, y, 0, 0, 182, 3);
	drawTexturedModalRect(x, y + 19, 0, 19, 182, 3);
	drawTexturedModalRect(x, y + 3, 0, 3, 3, 16);
	for (int_t slot = 0; slot < 8; ++slot)
		drawTexturedModalRect(x + slot * 20 + 19, y + 3, slot * 20 + 19, 3, 4, 16);
	drawTexturedModalRect(x + 179, y + 3, 179, 3, 3, 16);

	renderColor4f(1.0f, 1.0f, 1.0f, legacyHotbarSlotOpacity());
	for (int_t slot = 0; slot < 9; ++slot)
		drawTexturedModalRect(x + slot * 20 + 3, y + 3, slot * 20 + 3, 3, 16, 16);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	// LCE selection frame: the full 24x24 art (the outer pixels stick out one
	// unit above and below the bar).
	drawTexturedModalRect((x - 1) + currentItem * 20, y - 1, 0, 22, 24, 24);
}

#if defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
void GuiIngame::ps2RenderHotbarFrame(int_t sw, int_t sh, int_t currentItem)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		zLevel = -90.0f;
		drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
		drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const bool needsCompile = !cache.hotbarValid || cache.hotbarWidth != sw ||
	cache.hotbarHeight != sh || cache.hotbarItem != currentItem;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		appendTexturedModalRect(tessellator, zLevel, sw / 2 - 91, sh - 22, 0, 0, 182, 22);
		appendTexturedModalRect(tessellator, zLevel,
								(sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
		cache.hotbarValid = tessellator.finishStaticMesh(cache.hotbar);
		if (cache.hotbarValid)
		{
			cache.hotbarWidth = sw;
			cache.hotbarHeight = sh;
			cache.hotbarItem = currentItem;
		}
	}

	if (cache.hotbarValid && renderStaticMeshDraw(cache.hotbar))
		return;

	cache.hotbarValid = false;
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
	drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
}

void GuiIngame::ps2RenderCrosshair(int_t sw, int_t sh)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		zLevel = -90.0f;
		drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const bool needsCompile = !cache.crosshairValid || cache.crosshairWidth != sw || cache.crosshairHeight != sh;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		appendTexturedModalRect(tessellator, zLevel, sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
		cache.crosshairValid = tessellator.finishStaticMesh(cache.crosshair);
		if (cache.crosshairValid)
		{
			cache.crosshairWidth = sw;
			cache.crosshairHeight = sh;
		}
	}

	if (cache.crosshairValid && renderStaticMeshDraw(cache.crosshair))
		return;

	cache.crosshairValid = false;
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
}

void GuiIngame::ps2RenderPlayerStatusHud(int_t sw, int_t sh)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		renderPlayerStatusHudUncached(sw, sh);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const PcLegacyHudStatusState state = makeHudStatusState(mc);
	if (!pcLegacyCanCacheHudStatus(state))
	{
		cache.statusValid = false;
		renderPlayerStatusHudUncached(sw, sh);
		return;
	}

	const unsigned long long signature = static_cast<unsigned long long>(pcLegacyHudStatusSignature(state));
	const bool needsCompile = !cache.statusValid || cache.statusWidth != sw || cache.statusHeight != sh ||
	cache.statusSignature != signature;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		renderPlayerStatusHudGeometry(sw, sh, &tessellator);
		cache.statusValid = tessellator.finishStaticMesh(cache.status);
		if (cache.statusValid)
		{
			cache.statusWidth = sw;
			cache.statusHeight = sh;
			cache.statusSignature = signature;
		}
	}

	// The cached mesh replays geometry only, and the icons.png bind belongs
	// to the crosshair block that an open screen skips -- see
	// renderPlayerStatusHudUncached. Bind it here too.
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
	if (cache.statusValid && renderStaticMeshDraw(cache.status))
		return;

	cache.statusValid = false;
	renderPlayerStatusHudUncached(sw, sh);
}
#endif

void GuiIngame::renderGameOverlay(float_t partialTick, bool showDebug, int_t mouseX, int_t mouseY)
{
	ScaledResolution sr(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	int_t sw = sr.getScaledWidth();
	int_t sh = sr.getScaledHeight();
	FontRenderer *fr = mc->fontRenderer;

	mc->entityRenderer->setupOverlayRendering();
	resetOverlayGLState();

	#if defined(CTR_PLATFORM)
	// Dual-screen gameplay: the bottom panel carries the touch layer --
	// hotbar, coordinates and the inventory/crafting/pause buttons. Only
	// while no GuiScreen is open: any screen (pause, inventory, chat) owns
	// the panel through EntityRenderer's wrapper, and a second pass here
	// would clear it away.
	if (mc->currentScreen == nullptr && renderBottomPanelBegin())
	{
		renderGameplayBottomPanel(partialTick);
		renderBottomPanelEnd();
		// The panel's widgets draw through Gui::drawRect, whose vanilla
		// epilogue leaves Blend disabled. The overlays right below -- vignette,
		// pumpkin blur, portal -- inherit the blend state instead of enabling
		// it themselves (vanilla's renderPumpkinBlur only sets the blend FUNC,
		// renderGameOverlay's reset above is what turns GL_BLEND on), and the
		// citro3d backend spells a disabled blend as opaque identity factors:
		// the pumpkin blur painted the top screen solid black in gameplay,
		// while any open GuiScreen (no panel pass between the two) still
		// showed it translucent. Re-assert the same 2D state here, exactly
		// like the entity-state reset further down does.
		resetOverlayGLState();
	}
	#endif

	if (Minecraft::isFancyGraphicsEnabled())
		renderVignette(mc->thePlayer->getEntityBrightness(partialTick), sw, sh);

	ItemStack *helmet = mc->thePlayer->inventory->armorItemInSlot(3);
	if (!mc->gameSettings->thirdPersonView && helmet != nullptr && helmet->itemID == Block::pumpkin->blockID)
		renderPumpkinBlur(sw, sh);

	float_t portalIntensity = mc->thePlayer->prevTimeInPortal
	+ (mc->thePlayer->timeInPortal - mc->thePlayer->prevTimeInPortal) * partialTick;
	if (!mc->thePlayer->isPotionActive(Potion::confusion) && portalIntensity > 0.0f)
		renderPortalOverlay(portalIntensity, sw, sh);

	// Las entidades pueden dejar GL_BLEND, GL_COLOR, matriz de textura o blend func
	// en un estado no apto para 2D. Reiniciar aca evita hotbar verde/transparente.
	resetOverlayGLState();

	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/gui.png"));
	InventoryPlayer *inv = mc->thePlayer->inventory;
	const bool isSplit = mc->isSplitScreenActive();
	const bool legacyUi = mc->gameSettings->legacyUI;
	const int_t hudBottomInset = legacyUi ? legacyHudBottomInset(isSplit) : 0;
	const int_t hudHeight = sh - hudBottomInset;
	// Legacy containers/crafting/pause hide the hotbar+status cluster behind
	// their own panels, like the Wii build does. Chat is not a pause screen and
	// keeps the HUD visible.
	const bool hideHotbarHud = legacyUi && (!LegacyInterfaceSettings::displayHud ||
		(mc->currentScreen != nullptr &&
		 ((mc->currentScreen->doesGuiPauseGame() && dynamic_cast<GuiChat *>(mc->currentScreen) == nullptr) ||
		  dynamic_cast<GuiContainer *>(mc->currentScreen) != nullptr ||
		  dynamic_cast<LegacyCraftingScreen *>(mc->currentScreen) != nullptr)));
	#if !defined(CTR_PLATFORM)
	if (!hideHotbarHud)
	{
		if (legacyUi)
		{
			beginLegacyHudTransform(sw, hudHeight);
			drawLegacyHotbarFrame(sw, hudHeight, inv->currentItem);
			endLegacyHudTransform();
		}
		else
		{
			#if PLATFORM_PC_LEGACY
			pcLegacyRenderHotbarFrame(sw, hudHeight, inv->currentItem);
			#elif defined(PS2_PLATFORM)
			ps2RenderHotbarFrame(sw, hudHeight, inv->currentItem);
			#else
			zLevel = -90.0f;
			drawTexturedModalRect(sw / 2 - 91, hudHeight - 22, 0,  0, 182, 22);
			drawTexturedModalRect((sw / 2 - 91 - 1) + inv->currentItem * 20, hudHeight - 22 - 1, 0, 22, 24, 22);
			zLevel = 0.0f;
			#endif
		}
	}
	#endif

	if (!showDebug)
	{
		renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::OneMinusDstColor, RenderBlendFactor::OneMinusSrcColor);
		#if PLATFORM_PC_LEGACY
		pcLegacyRenderCrosshair(sw, sh);
		#elif defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
		ps2RenderCrosshair(sw, sh);
		#else
		drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
		#endif
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}

	renderBossHealth();

	// [FIX DEFENSIVO] Verificación contra nullptr en mc->playerController antes de consultar shouldDrawHUD()
	if (!hideHotbarHud && mc->playerController != nullptr && mc->playerController->shouldDrawHUD())
	{
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		#if !defined(CTR_PLATFORM)
		if (legacyUi)
			beginLegacyHudTransform(sw, hudHeight);
		#endif
		#if PLATFORM_PSP
		renderPlayerStatusHudUncached(sw, hudHeight);
		#elif PLATFORM_PC_LEGACY
		pcLegacyRenderPlayerStatusHud(sw, hudHeight);
		#elif defined(PS2_PLATFORM) || defined(CTR_PLATFORM)
		ps2RenderPlayerStatusHud(sw, hudHeight);
		#else
		renderPlayerStatusHudUncached(sw, hudHeight);
		#endif
		#if !defined(CTR_PLATFORM)
		if (legacyUi)
			endLegacyHudTransform();
		#endif
	}

	renderDisable(RenderCapability::Blend);
	renderEnable(RenderCapability::RescaleNormal);
	#if PLATFORM_PROFILE_RENDER_PHASES
	const std::uint32_t cycHudItems = platformProfileRenderPhaseBegin();
	#endif
	RenderHelper::enableGUIStandardItemLighting();
	#if !defined(CTR_PLATFORM)
	if (legacyUi)
		beginLegacyHudTransform(sw, hudHeight);
	for (int_t l1 = 0; l1 < 9 && !hideHotbarHud; l1++)
	{
		int_t ix = (sw / 2 - 90) + l1 * 20 + 2;
		int_t iy = hudHeight - 16 - 3;
		renderInventorySlot(l1, ix, iy, partialTick);
	}
	if (legacyUi)
		endLegacyHudTransform();
	#endif
	RenderHelper::disableStandardItemLighting();
	#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudItems, PlatformRenderPhase::HudItems);
	#endif
	renderDisable(RenderCapability::RescaleNormal);
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	zLevel = 0.0f;

	if (mc->thePlayer->getSleepTimer() > 0)
	{
		renderDisable(RenderCapability::DepthTest);
		renderDisable(RenderCapability::AlphaTest);
		int_t sleepT = mc->thePlayer->getSleepTimer();
		float_t f3 = (float_t)sleepT / 100.0f;
		if (f3 > 1.0f) f3 = 1.0f - (float_t)(sleepT - 100) / 10.0f;
		int_t sleepColor = JavaArithmetic::intShl((int_t)(220.0f * f3), 24) | 0x101020;
		drawRect(0, 0, sw, sh, sleepColor);
		renderEnable(RenderCapability::AlphaTest);
		renderEnable(RenderCapability::DepthTest);
	}

	// [FIX DEFENSIVO] Verificación contra nullptr en mc->playerController
	if (!hideHotbarHud && mc->playerController != nullptr && mc->playerController->func_35642_f() && mc->thePlayer->experienceLevel > 0)
	{
		const std::string level = std::to_string(mc->thePlayer->experienceLevel);
		const int_t color = 0x80ff20;
		#if defined(CTR_PLATFORM)
		// The level number rides the icon row at 2x the font -- the same
		// size class as the coordinates strip -- keeping vanilla's outline
		// (the +/-1 local units scale to +/-2 world pixels).
		renderPushMatrix();
		renderTranslate(static_cast<float_t>(sw) * 0.5f, 0.0f, 0.0f);
		renderScale(2.0f, 2.0f, 1.0f);
		const int_t lx = -fr->getStringWidth(level) / 2;
		fr->drawString(level, lx + 1, 6, 0);
		fr->drawString(level, lx - 1, 6, 0);
		fr->drawString(level, lx, 6 + 1, 0);
		fr->drawString(level, lx, 6 - 1, 0);
		fr->drawString(level, lx, 6, color);
		renderPopMatrix();
		#else
		const int_t x = (sw - fr->getStringWidth(level)) / 2;
		const int_t y = hudHeight - 35;
		fr->drawString(level, x + 1, y, 0);
		fr->drawString(level, x - 1, y, 0);
		fr->drawString(level, x, y + 1, 0);
		fr->drawString(level, x, y - 1, 0);
		fr->drawString(level, x, y, color);
		#endif
	}

	if (mc->gameSettings->showFps && !mc->gameSettings->showDebugInfo)
		renderFpsOverlay(fr);
	if (mc->gameSettings->showCoordinates && !mc->gameSettings->showDebugInfo)
		renderCoordinatesOverlay(fr);
	if (mc->gameSettings->showDebugInfo)
		renderDebugOverlay(fr, sw);

	if (recordPlayingUpFor > 0)
	{
		float_t f2 = (float_t)recordPlayingUpFor - partialTick;
		int_t alpha = (int_t)((f2 * 256.0f) / 20.0f);
		if (alpha > 255) alpha = 255;
		if (alpha > 0)
		{
			renderPushMatrix();
			renderTranslate((float_t)(sw / 2), (float_t)(sh - 70), 0.0f);
			renderEnable(RenderCapability::Blend);
			renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
			int_t color = 0xffffff;
			if (field_22065_l)
				color = hsbToRgb(f2 / 50.0f, 0.7f, 0.6f) & 0xffffff;
			fr->drawString(recordPlaying, -fr->getStringWidth(recordPlaying) / 2, -4, JavaArithmetic::intAdd(color, JavaArithmetic::intShl(alpha, 24)));
			renderDisable(RenderCapability::Blend);
			renderPopMatrix();
		}
	}

	int_t chatLines = 10;
	bool chatOpen = false;
	if (dynamic_cast<GuiChat *>(mc->currentScreen) != nullptr)
	{
		chatLines = 20;
		chatOpen = true;
	}

	#if PLATFORM_PROFILE_RENDER_PHASES
	const std::uint32_t cycHudText = platformProfileRenderPhaseBegin();
	#endif
	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderDisable(RenderCapability::AlphaTest);
	renderPushMatrix();
	// Anchored to hudHeight, not sh: the Legacy HUD lifts the hotbar and the
	// status bars by legacyHudBottomInset(), and the chat has to keep sitting
	// above them rather than on top of the hearts.
	renderTranslate(0.0f, (float_t)(hudHeight - 48), 0.0f);

	// Two passes so every line shares ONE text batch on FONT_IMMEDIATE
	// backends: the per-line interleave (background rect, then string) can
	// never batch. Rows do not overlap, so "all backgrounds then all strings"
	// blends to the same pixels in the same order per pixel.
	int_t lineAlpha[20];
	for (int_t i5 = 0; i5 < chatLines; ++i5)
	{
		lineAlpha[i5] = 0;
		if (i5 + chatScroll >= (int_t)chatMessageList.size())
			continue;
		ChatLine *line = chatMessageList[i5 + chatScroll];
		if (line->updateCounter >= 200 && !chatOpen) continue;
		float d = static_cast<float>(line->updateCounter) / 200.0f;
		d = 1.0f - d;
		d *= 10.0f;
		if (d < 0.0f) d = 0.0f;
		if (d > 1.0f) d = 1.0f;
		d *= d;
		int_t msgAlpha = static_cast<int_t>(255.0f * d);
		if (chatOpen) msgAlpha = 255;
		if (msgAlpha <= 0)
			continue;
		lineAlpha[i5] = msgAlpha;
		drawRect(2, -i5 * 9 - 1, 2 + 320, -i5 * 9 + 8, JavaArithmetic::intShl(msgAlpha / 2, 24));
	}
	fr->beginTextBatch();
	for (int_t i5 = 0; i5 < chatLines; ++i5)
	{
		if (lineAlpha[i5] <= 0)
			continue;
		fr->drawStringWithShadow(chatMessageList[i5 + chatScroll]->message, 2, -i5 * 9,
								 JavaArithmetic::intAdd(0xffffff, JavaArithmetic::intShl(lineAlpha[i5], 24)));
	}
	fr->endTextBatch();
	renderPopMatrix();

	EntityClientPlayerMP *clientPlayer = dynamic_cast<EntityClientPlayerMP *>(mc->thePlayer);
	if (clientPlayer != nullptr && mc->gameSettings->keyBindPlayerList != nullptr &&
		mc->gameSettings->keyBindPlayerList->pressed && clientPlayer->sendQueue != nullptr)
	{
		NetClientHandler *handler = clientPlayer->sendQueue;
		const std::vector<GuiPlayerInfo *> &players = handler->getPlayerNames();
		const int_t maxPlayers = std::max(1, handler->currentServerMaxPlayers);
		int_t columns = 1;
		int_t rows = maxPlayers;
		while (rows > 20)
		{
			++columns;
			rows = (maxPlayers + columns - 1) / columns;
		}

		int_t columnWidth = 300 / columns;
		if (columnWidth > 150)
			columnWidth = 150;
		const int_t left = (sw - columns * columnWidth) / 2;
		const int_t top = 10;
		drawRect(left - 1, top - 1, left + columnWidth * columns, top + 9 * rows, 0x80000000);

		// Three passes, same reason as the chat: the interleaved
		// rect/text/icon order per row cannot share one text batch, and the
		// rows never overlap, so the resequencing blends identically.
		for (int_t index = 0; index < maxPlayers; ++index)
		{
			const int_t x = left + (index % columns) * columnWidth;
			const int_t y = top + (index / columns) * 9;
			drawRect(x, y, x + columnWidth - 1, y + 8, 0x20ffffff);
		}
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		renderEnable(RenderCapability::AlphaTest);

		fr->beginTextBatch();
		for (int_t index = 0; index < maxPlayers && index < (int_t)players.size(); ++index)
		{
			if (players[index] == nullptr)
				continue;
			fr->drawStringWithShadow(players[index]->name,
									 left + (index % columns) * columnWidth,
									 top + (index / columns) * 9, 0xffffff);
		}
		fr->endTextBatch();

		renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
		for (int_t index = 0; index < maxPlayers && index < (int_t)players.size(); ++index)
		{
			if (players[index] == nullptr)
				continue;
			GuiPlayerInfo *info = players[index];
			int_t pingIcon = 0;
			if (info->responseTime < 0) pingIcon = 5;
			else if (info->responseTime < 150) pingIcon = 0;
			else if (info->responseTime < 300) pingIcon = 1;
			else if (info->responseTime < 600) pingIcon = 2;
			else if (info->responseTime < 1000) pingIcon = 3;
			else pingIcon = 4;

			zLevel += 100.0f;
			drawTexturedModalRect(left + (index % columns) * columnWidth + columnWidth - 12,
								  top + (index / columns) * 9, 0, 176 + pingIcon * 8, 10, 8);
			zLevel -= 100.0f;
		}
	}

	#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudText, PlatformRenderPhase::HudText);
	const std::uint32_t cycHudHints = platformProfileRenderPhaseBegin();
	#endif
	zLevel = 0.0f;
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderEnable(RenderCapability::Texture2D);
	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
#if defined(PS2_PLATFORM)
	// Legacy Console corner character: only while flying/sneaking/sprinting/
	// riding, and only on the Legacy UI. Reset the 2D overlay state afterwards
	// because the model pass enables depth/lighting/cullface.
	if (LegacyInterfaceSettings::displayHud)
	{
		LegacyPlayerIndicator::render(mc, sw, sh);
		resetOverlayGLState();
	}
#endif
	LegacyControlTooltipHud::render(mc, sw, sh);
	if (!mc->isSplitScreenActive())
		LegacyTipHud::render(mc, sw, sh);
	#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudHints, PlatformRenderPhase::HudHints);
	#endif
	ModManager::getInstance().onRenderGameOverlay(this, sw, sh, partialTick);
	finishOverlayGLState();
}

#if defined(CTR_PLATFORM)
void GuiIngame::renderGameplayBottomPanel(float_t partialTick)
{
	// The crafting button's request lands here (DsInput only flags it --
	// a fixed key code reached OptiFine's zoom on real settings, and the
	// crafting binding itself may be anything): open the Legacy crafting
	// screen directly, in its 2x2 inventory mode, under exactly the
	// conditions Minecraft's own key handler uses.
	if (platformConsumeTouchCraftRequest() && mc->gameSettings != nullptr &&
		mc->gameSettings->legacyCrafting && mc->gameSettings->legacyUI &&
		mc->playerController != nullptr && !mc->playerController->isInCreativeMode())
	{
		mc->displayGuiScreen(new LegacyCraftingScreen(mc->thePlayer->inventory,
													  mc->theWorld, 0, 0, 0, true, mc->thePlayer));
		return;
	}

	// Called inside renderBottomPanelBegin/End, whose projection is this
	// panel's own 320x240 canvas -- every constant below is a panel pixel
	// from TouchHudLayout.h. The rest of the panel stays the camera pad.
	//
	// Everything draws at zLevel 0: the panel's depth buffer is cleared to
	// its near plane every pass, and every widget that has always rendered
	// here (the menus, the containers) draws at z >= 0. The first cut drew
	// at -90 like the top HUD, and the depth test rejected every textured
	// quad -- only the z=0 rects showed, which is exactly how the bug
	// looked on hardware.
	zLevel = 0.0f;

	// The side-swap setting lands here, once per frame: both this draw and
	// DsInput's hit-test read touchHud::swappedSides, so a mid-session
	// toggle applies on the next frame and the tappable surface can never
	// disagree with the drawn one.
	touchHud::swappedSides = mc->gameSettings != nullptr && mc->gameSettings->touchHudSwap;

	// Pocket-Edition-style pad tap (see DsInput): a short touch on the
	// camera pad. On a block it places/interacts (button 1); on air it
	// swings/hits (button 0). The USE path (eat food, draw bow, block)
	// is the HOLD gesture, not the tap — Pocket Edition's split.
	if (platformConsumeTouchPadTap())
	{
		const bool targetsBlock = mc->objectMouseOver != nullptr &&
		mc->objectMouseOver->entityHit == nullptr;
		const int_t tapButton = targetsBlock ? 1 : 0;
		lwjgl::Mouse::detail::pushButton(tapButton, true, 0, 0);
		lwjgl::Mouse::detail::pushButton(tapButton, false, 0, 0);
	}

	// Tell DsInput what the crosshair targets so the pad-hold gesture can
	// route break (button 0, on a block) vs use-item (button 1, on air —
	// eat food, draw bow, block with sword).
	platformSetCrosshairTargetsBlock(mc->objectMouseOver != nullptr);

	// The classic menu backdrop: the dirt texture tiled at 32 px and
	// darkened, the same surface GuiScreen::drawBackground lays under the
	// Java menus ("gray like the original", owner call).
	{
		Tessellator *bgTess = &Tessellator::instance;
		constexpr float BG_TILE = 32.0f;
		renderDisable(RenderCapability::Lighting);
		renderDisable(RenderCapability::Fog);
		renderBindTexture(mc->renderEngine->getTexture("/gui/background.png"));
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		bgTess->startDrawingQuads();
		bgTess->setColorOpaque_I(0x404040);
		bgTess->addVertexWithUV(0, static_cast<float_t>(touchHud::PANEL_HEIGHT), 0.0f, 0.0f,
								static_cast<float_t>(touchHud::PANEL_HEIGHT) / BG_TILE);
		bgTess->addVertexWithUV(static_cast<float_t>(touchHud::PANEL_WIDTH),
								static_cast<float_t>(touchHud::PANEL_HEIGHT), 0.0f,
								static_cast<float_t>(touchHud::PANEL_WIDTH) / BG_TILE,
								static_cast<float_t>(touchHud::PANEL_HEIGHT) / BG_TILE);
		bgTess->addVertexWithUV(static_cast<float_t>(touchHud::PANEL_WIDTH), 0.0f, 0.0f,
								static_cast<float_t>(touchHud::PANEL_WIDTH) / BG_TILE, 0.0f);
		bgTess->addVertexWithUV(0, 0.0f, 0.0f, 0.0f, 0.0f);
		bgTess->draw();
	}

	InventoryPlayer *inv = mc->thePlayer->inventory;

	// Touch hotbar: the vanilla 182x22 strip stretched across the panel's
	// full width -- nine equal slots, wide enough for fingers.
	renderBindTexture(mc->renderEngine->getTexture("/gui/gui.png"));
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	{
		Tessellator *tess = &Tessellator::instance;
		constexpr float INV = 1.0f / 256.0f;
		const int_t slotW = touchHud::HOTBAR_W / touchHud::HOTBAR_SLOTS;
		const int_t selX = touchHud::HOTBAR_X + inv->currentItem * slotW;

		tess->startDrawingQuads();
		tess->setColorOpaque_I(0xffffff);
		tess->addVertexWithUV(touchHud::HOTBAR_X, touchHud::HOTBAR_Y + touchHud::HOTBAR_H, zLevel, 0.0f, 22.0f * INV);
		tess->addVertexWithUV(touchHud::HOTBAR_X + touchHud::HOTBAR_W, touchHud::HOTBAR_Y + touchHud::HOTBAR_H, zLevel, 182.0f * INV, 22.0f * INV);
		tess->addVertexWithUV(touchHud::HOTBAR_X + touchHud::HOTBAR_W, touchHud::HOTBAR_Y, zLevel, 182.0f * INV, 0.0f);
		tess->addVertexWithUV(touchHud::HOTBAR_X, touchHud::HOTBAR_Y, zLevel, 0.0f, 0.0f);
		// The selection frame, stretched over the selected slot.
		tess->addVertexWithUV(selX - 1, touchHud::HOTBAR_Y - 1 + touchHud::HOTBAR_H, zLevel, 0.0f, 44.0f * INV);
		tess->addVertexWithUV(selX + slotW + 1, touchHud::HOTBAR_Y - 1 + touchHud::HOTBAR_H, zLevel, 24.0f * INV, 44.0f * INV);
		tess->addVertexWithUV(selX + slotW + 1, touchHud::HOTBAR_Y - 1, zLevel, 24.0f * INV, 22.0f * INV);
		tess->addVertexWithUV(selX - 1, touchHud::HOTBAR_Y - 1, zLevel, 0.0f, 22.0f * INV);
		tess->draw();
	}

	// Player coordinates, centred on a translucent black strip a little
	// below the hotbar (the same strip style the title's "A Select" row
	// uses), at 2x the UI font (owner call: +200%). The OptiCraft Options
	// "Touch Coords" toggle hides the strip entirely.
	if (mc->gameSettings == nullptr || mc->gameSettings->touchCoords)
	{
		const std::string coords = "X:"
		+ std::to_string(MathHelper::floor_double(mc->thePlayer->posX)) + " Y:"
		+ std::to_string(MathHelper::floor_double(mc->thePlayer->posY)) + " Z:"
		+ std::to_string(MathHelper::floor_double(mc->thePlayer->posZ));
		drawRect(0, touchHud::COORDS_BAR_TOP, touchHud::PANEL_WIDTH, touchHud::COORDS_BAR_BOTTOM,
				 static_cast<int_t>(0x88000000u));
		const int_t textX = (touchHud::PANEL_WIDTH - mc->fontRenderer->getStringWidth(coords) * 2) / 2;
		renderPushMatrix();
		renderTranslate(static_cast<float_t>(textX), static_cast<float_t>(touchHud::COORDS_TEXT_Y), 0.0f);
		renderScale(2.0f, 2.0f, 1.0f);
		mc->fontRenderer->drawStringWithShadow(coords, 0, 0, 0xffffff);
		renderPopMatrix();
	}

	// Map slot: ReiMinimap's renderer, driven natively (no mod registration,
	// no mod menu — the class is compiled into the binary and called
	// directly). The OptiCraft Options "Touch Map" toggle hides the slot.
	if (mc->gameSettings == nullptr || mc->gameSettings->touchMap)
	{
		ReiMinimap &minimap = ReiMinimap::getInstance();
		minimap.init(mc);
		minimap.setEnabled(true);
		minimap.update();
		// ReiMinimap anchors its render at (screenWidth-64-6, 6). Pass a
		// fake screenWidth of 70 so the map lands at (0, 6) in local
		// space, then translate + scale into the slot. The 64 px map
		// stretches to the slot's full size; the cardinal-direction
		// labels and the border scale with it.
		const float_t mapScale = static_cast<float_t>(touchHud::MINIMAP_SIZE) / 64.0f;
		renderPushMatrix();
		renderTranslate(static_cast<float_t>(touchHud::minimapX()),
						static_cast<float_t>(touchHud::MINIMAP_Y) - 6.0f * mapScale, 0.0f);
		renderScale(mapScale, mapScale, 1.0f);
		minimap.render(this, 70, touchHud::PANEL_HEIGHT, partialTick);
		renderPopMatrix();
	}

	// The hotbar's item icons: the same path the containers use, centred
	// in each stretched slot.
	RenderHelper::enableGUIStandardItemLighting();
	for (int_t slot = 0; slot < 9; ++slot)
	{
		const int_t slotW = touchHud::HOTBAR_W / touchHud::HOTBAR_SLOTS;
		renderTouchHotbarSlot(slot, touchHud::HOTBAR_X + slot * slotW + (slotW - 16) / 2,
							  touchHud::HOTBAR_Y + (touchHud::HOTBAR_H - 16) / 2, partialTick);
	}
	RenderHelper::disableStandardItemLighting();

	// Action buttons down the right edge: inventory (chest front), crafting
	// (workbench top), pause (procedural bars), jump (procedural up arrow).
	drawTouchHudButton(touchHud::BUTTON_INVENTORY_Y, "/terrain.png", 27);
	// Creative cannot craft (Minecraft's own key handler refuses the
	// screen there), so the button hides with the mode.
	if (mc->playerController == nullptr || !mc->playerController->isInCreativeMode())
		drawTouchHudButton(touchHud::BUTTON_CRAFTING_Y, "/terrain.png", 43);
	drawTouchHudButton(touchHud::BUTTON_PAUSE_Y, nullptr, 0);
	drawTouchHudButton(touchHud::BUTTON_JUMP_Y, nullptr, 1);
}

void GuiIngame::renderTouchChestIcon(int_t x, int_t y)
{
	// 2D front-face icon cropped straight from /item/chest.png (64x64),
	// never a 3D/tile-entity render on the HUD pass. Two stacked quads
	// filling the full 24x24 icon cell (same size as the terrain-tile
	// buttons, e.g. the crafting table), using the same ModelChest UVs
	// the 3D model uses:
	//   lid front  = chestLid  front face, u 14..28 / v 14..19 (5px -> 8)
	//   body front = chestBelow front face, u 14..28 / v 33..43 (10px -> 16)
	//   latch      = chestKnob front face, u 1..3 / v 1..5 (silver, on top)
	// -> the classic closed-chest look at 24x24, matching the other icons.
	// Java-convention UVs, same convention the terrain icons above use.
	if (mc == nullptr || mc->renderEngine == nullptr)
		return;
	renderBindTexture(mc->renderEngine->getTexture("/item/chest.png"));
	Tessellator *tess = &Tessellator::instance;
	const float_t inv = 1.0f / 64.0f;

	tess->startDrawingQuads();
	tess->setColorOpaque_I(0xffffff);
	tess->addVertexWithUV(x, y + 8, zLevel, 14.0f * inv, 19.0f * inv);
	tess->addVertexWithUV(x + 24, y + 8, zLevel, 28.0f * inv, 19.0f * inv);
	tess->addVertexWithUV(x + 24, y, zLevel, 28.0f * inv, 14.0f * inv);
	tess->addVertexWithUV(x, y, zLevel, 14.0f * inv, 14.0f * inv);
	tess->draw();

	tess->startDrawingQuads();
	tess->setColorOpaque_I(0xffffff);
	tess->addVertexWithUV(x, y + 24, zLevel, 14.0f * inv, 43.0f * inv);
	tess->addVertexWithUV(x + 24, y + 24, zLevel, 28.0f * inv, 43.0f * inv);
	tess->addVertexWithUV(x + 24, y + 8, zLevel, 28.0f * inv, 33.0f * inv);
	tess->addVertexWithUV(x, y + 8, zLevel, 14.0f * inv, 33.0f * inv);
	tess->draw();

	// chestKnob latch front face: silver pixels at u 1..3 / v 1..5 (2x4),
	// centred horizontally and straddling the lid seam (row 8), the same
	// proportion the 3D model gives it (2/14 of the width).
	tess->startDrawingQuads();
	tess->setColorOpaque_I(0xffffff);
	tess->addVertexWithUV(x + 10, y + 11, zLevel, 1.0f * inv, 5.0f * inv);
	tess->addVertexWithUV(x + 13, y + 11, zLevel, 3.0f * inv, 5.0f * inv);
	tess->addVertexWithUV(x + 13, y + 5, zLevel, 3.0f * inv, 1.0f * inv);
	tess->addVertexWithUV(x + 10, y + 5, zLevel, 1.0f * inv, 1.0f * inv);
	tess->draw();
}

void GuiIngame::drawTouchHudButton(int_t y, const char *iconTexture, int_t iconTile)
{
	zLevel = 0.0f;
	// A BUTTON_W x BUTTON_H tile: translucent black fill, a light frame,
	// and a 24x24 icon drawn from the game's own terrain atlas -- the same
	// convention the dual-screen main-menu button icons use. The column
	// follows the side-swap setting (buttonX), so the drawn and tappable
	// columns move together.
	const int_t bx = touchHud::buttonX();
	drawRect(bx, y, bx + touchHud::BUTTON_W, y + touchHud::BUTTON_H,
			 static_cast<int_t>(0xB0000000u));
	drawRect(bx, y, bx + touchHud::BUTTON_W, y + 1, 0x80ffffff);
	drawRect(bx, y + touchHud::BUTTON_H - 1,
			 bx + touchHud::BUTTON_W, y + touchHud::BUTTON_H, 0x80000000);

	const int_t iconX = bx + (touchHud::BUTTON_W - 24) / 2;
	const int_t iconY = y + (touchHud::BUTTON_H - 24) / 2;
	if (iconTexture == nullptr)
	{
		if (iconTile == 0)
		{
			// Pause: the universal two-bar glyph, plain quads.
			drawRect(iconX + 6, iconY + 2, iconX + 10, iconY + 22, 0xffffffff);
			drawRect(iconX + 14, iconY + 2, iconX + 18, iconY + 22, 0xffffffff);
			return;
		}
		// Jump: a block arrow pointing up, the same plain-quad style as the
		// pause bars so the two procedural glyphs read as a pair -- a
		// three-step chevron head over a centred stem, inside the 24x24
		// cell the terrain-tile icons use.
		drawRect(iconX + 10, iconY + 2, iconX + 14, iconY + 6, 0xffffffff);
		drawRect(iconX + 8, iconY + 6, iconX + 16, iconY + 10, 0xffffffff);
		drawRect(iconX + 6, iconY + 10, iconX + 18, iconY + 14, 0xffffffff);
		drawRect(iconX + 10, iconY + 14, iconX + 14, iconY + 22, 0xffffffff);
		return;
	}

	// The chest button icon (terrain tile 27) is the one cell modern packs
	// blank out on purpose -- a 1.x+ pack keeps the chest OUT of the
	// terrain atlas (it is a tile entity with its own sheet), so the
	// terrain-sampled icon renders as an empty cell. Crop the chest FRONT
	// from /item/chest.png instead: pack-proof (the sheet always exists,
	// incl. the vanilla fallback) and no tile-entity render on the HUD pass.
	if (iconTile == 27 && iconTexture != nullptr &&
		std::strcmp(iconTexture, "/terrain.png") == 0)
	{
		renderTouchChestIcon(iconX, iconY);
		return;
	}

	renderBindTexture(mc->renderEngine->getTexture(iconTexture));
	Tessellator *tess = &Tessellator::instance;
	const float u0 = static_cast<float>(iconTile % 16) / 16.0f;
	const float v0 = static_cast<float>(iconTile / 16) / 16.0f;
	tess->startDrawingQuads();
	tess->setColorOpaque_I(0xffffff);
	tess->addVertexWithUV(iconX, iconY + 24, zLevel, u0, v0 + 1.0f / 16.0f);
	tess->addVertexWithUV(iconX + 24, iconY + 24, zLevel, u0 + 1.0f / 16.0f, v0 + 1.0f / 16.0f);
	tess->addVertexWithUV(iconX + 24, iconY, zLevel, u0 + 1.0f / 16.0f, v0);
	tess->addVertexWithUV(iconX, iconY, zLevel, u0, v0);
	tess->draw();
}
#endif

void GuiIngame::renderPumpkinBlur(int_t w, int_t h)
{
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderDisable(RenderCapability::AlphaTest);
	renderBindTexture(mc->renderEngine->getTexture("%blur%/misc/pumpkinblur.png"));
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, 0.0f, 1.0f);
	tess->addVertexWithUV(w, h, -90.0f, 1.0f, 1.0f);
	tess->addVertexWithUV(w, 0, -90.0f, 1.0f, 0.0f);
	tess->addVertexWithUV(0, 0, -90.0f, 0.0f, 0.0f);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::AlphaTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiIngame::renderVignette(float_t brightness, int_t w, int_t h)
{
	float_t f = 1.0f - brightness;
	if (f < 0.0f) f = 0.0f;
	if (f > 1.0f) f = 1.0f;
	prevVignetteBrightness += (f - prevVignetteBrightness) * 0.01f;
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::Zero, RenderBlendFactor::OneMinusSrcColor);
	renderColor4f(prevVignetteBrightness, prevVignetteBrightness, prevVignetteBrightness, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("%blur%/misc/vignette.png"));
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, 0.0f, 1.0f);
	tess->addVertexWithUV(w, h, -90.0f, 1.0f, 1.0f);
	tess->addVertexWithUV(w, 0, -90.0f, 1.0f, 0.0f);
	tess->addVertexWithUV(0, 0, -90.0f, 0.0f, 0.0f);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
}

void GuiIngame::renderPortalOverlay(float_t intensity, int_t w, int_t h)
{
	if (intensity < 1.0f)
	{
		intensity *= intensity;
		intensity *= intensity;
		intensity = intensity * 0.8f + 0.2f;
	}
	renderDisable(RenderCapability::AlphaTest);
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, intensity);
	renderBindTexture(mc->renderEngine->getTexture("/terrain.png"));
	float_t u1 = (float_t)(Block::portal->blockIndexInTexture % 16)       / 16.0f;
	float_t v1 = (float_t)(Block::portal->blockIndexInTexture / 16)       / 16.0f;
	float_t u2 = (float_t)(Block::portal->blockIndexInTexture % 16 + 1)   / 16.0f;
	float_t v2 = (float_t)(Block::portal->blockIndexInTexture / 16 + 1)   / 16.0f;
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, u1, v2);
	tess->addVertexWithUV(w, h, -90.0f, u2, v2);
	tess->addVertexWithUV(w, 0, -90.0f, u2, v1);
	tess->addVertexWithUV(0, 0, -90.0f, u1, v1);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::AlphaTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

#if defined(CTR_PLATFORM)
void GuiIngame::renderTouchHotbarSlot(int_t slot, int_t x, int_t y, float_t partialTick)
{
	ItemStack *stack = mc->thePlayer->inventory->mainInventory[slot];

	// Live-only slots: the pickup pop animation scales on the partial tick
	// and the enchantment glint slides its UVs on the wall clock
	// (RenderItem::renderGuiItemGlint) -- both must draw every frame, so
	// they bypass the list cache entirely.
	const bool dynamic = stack != nullptr &&
	((static_cast<float_t>(stack->animationsToGo) - partialTick) > 0.0f || stack->hasEffect());

	if (ctrHotbarListBase == 0)
		ctrHotbarListBase = renderGenerateDisplayLists(9);
	const int_t list = ctrHotbarListBase + slot;

	if (dynamic)
	{
		// Not cached this frame AND force a re-record once it settles.
		ctrHotbarSignature[slot] = -1;
		renderInventorySlot(slot, x, y, partialTick);
		return;
	}

	// Content signature: everything renderItemIntoGUI / the overlay can
	// ever draw derives from these three fields (the icon and damage bar
	// come from itemID+damage, the stack count text from stackSize).
	long_t signature = 0;
	if (stack != nullptr)
	{
		signature = 1;
		signature = signature * 1000003 + stack->itemID;
		signature = signature * 1000003 + stack->getItemDamage();
		signature = signature * 1000003 + stack->stackSize;
	}

	if (ctrHotbarSignature[slot] != signature)
	{
		// Re-record into the slot's display list: on this backend the
		// capture is linear-resident and replays with zero per-frame
		// staging (see DisplayListEntry).
		renderBeginDisplayList(list);
		if (stack != nullptr)
		{
			itemRenderer->renderItemIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
			itemRenderer->renderItemOverlayIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		}
		renderEndDisplayList();
		ctrHotbarSignature[slot] = signature;
	}
	if (stack != nullptr)
		renderCallDisplayList(list);
}
#endif

void GuiIngame::renderInventorySlot(int_t slot, int_t x, int_t y, float_t partialTick)
{
	ItemStack *stack = mc->thePlayer->inventory->mainInventory[slot];
	if (stack == nullptr) return;

	float_t animF = (float_t)stack->animationsToGo - partialTick;
	if (animF > 0.0f)
	{
		renderPushMatrix();
		float_t scale = 1.0f + animF / 5.0f;
		renderTranslate((float_t)(x + 8), (float_t)(y + 12), 0.0f);
		renderScale(1.0f / scale, (scale + 1.0f) / 2.0f, 1.0f);
		renderTranslate(-(float_t)(x + 8), -(float_t)(y + 12), 0.0f);
	}
	itemRenderer->renderItemIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	if (animF > 0.0f) renderPopMatrix();
	itemRenderer->renderItemOverlayIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
}

void GuiIngame::updateTick()
{
	// Tips only age while they can be seen, so one queued behind a loading or
	// pause screen is not spent before the player is back in the world.
	if (mc->currentScreen == nullptr)
		LegacyTipHud::tick();
	if (recordPlayingUpFor > 0) recordPlayingUpFor--;
	updateCounter++;
	for (int_t i = 0; i < (int_t)chatMessageList.size(); i++)
		chatMessageList[i]->updateCounter++;
}

void GuiIngame::clearChatMessages()
{
	for (ChatLine *line : chatMessageList)
		delete line;
	chatMessageList.clear();
	sentMessages.clear();
	chatScroll = 0;
	isScrolled = false;
}

void GuiIngame::addChatMessage(const std::string &msg)
{
	const bool chatOpen = isChatOpen();
	jstring remaining(msg);
	bool firstLine = true;
	while (mc->fontRenderer->getStringWidth(remaining) > 320)
	{
		int_t split = 1;
		const int_t length = String::utf16Length(remaining);
		while (split < length &&
			mc->fontRenderer->getStringWidth(String::substringUtf16(remaining, 0, split + 1)) <= 320)
			++split;

		jstring line = String::substringUtf16(remaining, 0, split);
		if (!firstLine)
			line = " " + line;
		if (chatOpen && chatScroll > 0)
		{
			isScrolled = true;
			scrollChat(1);
		}
		chatMessageList.insert(chatMessageList.begin(), new ChatLine(line));
		remaining = String::substringUtf16(remaining, split, length);
		firstLine = false;
	}

	if (!firstLine)
		remaining = " " + remaining;
	if (chatOpen && chatScroll > 0)
	{
		isScrolled = true;
		scrollChat(1);
	}
	chatMessageList.insert(chatMessageList.begin(), new ChatLine(remaining));
	while ((int_t)chatMessageList.size() > 100)
	{
		delete chatMessageList.back();
		chatMessageList.pop_back();
	}
}

void GuiIngame::resetChatScroll()
{
	chatScroll = 0;
	isScrolled = false;
}

void GuiIngame::scrollChat(int_t amount)
{
	chatScroll += amount;
	int_t maxScroll = std::max(0, (int_t)chatMessageList.size() - 20);
	if (chatScroll > maxScroll)
		chatScroll = maxScroll;
	if (chatScroll <= 0)
	{
		chatScroll = 0;
		isScrolled = false;
	}
}

bool GuiIngame::isChatOpen() const
{
	return dynamic_cast<GuiChat *>(mc->currentScreen) != nullptr;
}

ChatClickData *GuiIngame::getChatClickData(int_t rawMouseX, int_t rawMouseY)
{
	if (!isChatOpen())
		return nullptr;
	ScaledResolution scaled(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	const double guiScale = scaled.getScaleFactorExact();
	int_t mouseY = static_cast<int_t>(rawMouseY / guiScale) - 40;
	int_t mouseX = static_cast<int_t>(rawMouseX / guiScale) - 3;
	if (mouseX < 0 || mouseY < 0)
		return nullptr;
	int_t visible = std::min(20, (int_t)chatMessageList.size());
	if (mouseX > 320 || mouseY >= 9 * visible)
		return nullptr;
	int_t lineIndex = mouseY / 9 + chatScroll;
	if (lineIndex < 0 || lineIndex >= (int_t)chatMessageList.size())
		return nullptr;
	return new ChatClickData(mc->fontRenderer, chatMessageList[lineIndex], mouseX, mouseY - (lineIndex - chatScroll) * 8 + lineIndex);
}

void GuiIngame::setRecordPlayingMessage(const std::string &record)
{
	recordPlaying = uiText("Now playing: ") + record;
	recordPlayingUpFor = 60;
	field_22065_l = true;
}

void GuiIngame::addChatMessageTranslate(const std::string &key)
{
	StringTranslate *tr = StringTranslate::getInstance();
	addChatMessage(tr->translateKey(key));
}
