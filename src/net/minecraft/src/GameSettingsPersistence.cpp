#include "platform/Log.h"
#include "GameSettings.h"
#include "Minecraft.h"
#include "Session.h"
#include "java/String.h"
#include "java/Arithmetic.h"
#ifdef PS2_PLATFORM
#include "util/CompactNumberFormat.h"
#endif

#ifndef PS2_PLATFORM
#include <locale>
#include <sstream>
#endif
#include <cstring>
#include <functional>
#include <stdexcept>
#include <unordered_set>

#include "Config.h"
#include "KeyBinding.h"
#include "MicrosoftAccount.h"
#include "ProtocolVersion.h"
#include "platform/GameSettingsBackend.h"
#if PLATFORM_PS2
#include "ps2/tuning/Ps2TuningRuntime.h"
#endif
#include "platform/PlatformKeyBindings.h"
#include "platform/PlatformTuning.h"
#include "platform/PlatformUserSettings.h"
#include "platform/world/ViewDistancePolicy.h"
#if defined(CTR_PLATFORM)
#include "3ds/input/DsInput.h"
#endif
#include "platform/Storage.h"
#include "net/minecraft/src/legacy/LegacyUiScalePolicy.h"
#include "skin/SkinManager.h"
#if PLATFORM_PC
#include "pc/PcFocusOn.h"
#include "pc/render/PcCudaAccelerator.h"
#include "pc/render/PcMultiGpuDetector.h"
#include "pc/render/PcOpenClAccelerator.h"
#include "pc/DiscordRichPresence.h"
#endif

#ifdef PS2_PLATFORM
namespace
{
	bool nextOptionLine(const std::string& text, std::size_t& position, std::string& line)
	{
		if (position >= text.size())
			return false;

		const std::size_t end = text.find('\n', position);
		if (end == std::string::npos)
		{
			line = text.substr(position);
			position = text.size();
		}
		else
		{
			line = text.substr(position, end - position);
			position = end + 1;
		}
		return true;
	}

	class Ps2OptionWriter
	{
	public:
		Ps2OptionWriter& operator<<(const char* value)
		{
			if (value != nullptr)
				text += value;
			return *this;
		}

		Ps2OptionWriter& operator<<(const std::string& value)
		{
			text += value;
			return *this;
		}

		Ps2OptionWriter& operator<<(int value)
		{
			text += CompactNumberFormat::integer(value);
			return *this;
		}

		Ps2OptionWriter& operator<<(unsigned int value)
		{
			text += CompactNumberFormat::integer(value);
			return *this;
		}

		Ps2OptionWriter& operator<<(float value)
		{
			text += CompactNumberFormat::javaFloat(value);
			return *this;
		}

		Ps2OptionWriter& operator<<(double value)
		{
			text += CompactNumberFormat::javaDouble(value);
			return *this;
		}

		const std::string& str() const
		{
			return text;
		}

	private:
		std::string text;
	};
}
#endif

static int_t parseIntJava(const std::string &value)
{
	int_t parsed = 0;
	if (!String::tryParseInt(value, parsed))
		throw std::invalid_argument("Invalid Java integer");
	return parsed;
}

namespace
{
	bool loadGenderConfigKey(PlayerGenderConfig &cfg, const char *prefix,
	                         const std::string &key, const std::string &value,
	                         const std::function<float(const std::string &)> &parseFloatFn)
	{
		const std::size_t prefixLen = std::strlen(prefix);
		if (key.compare(0, prefixLen, prefix) != 0)
			return false;
		const std::string field = key.substr(prefixLen);
		if (field == "gender")
		{
			const int_t raw = parseIntJava(value);
			cfg.gender = (raw >= 0 && raw <= 2) ? static_cast<PlayerGender>(raw) : PlayerGender::Male;
			return true;
		}
		if (field == "size")               { cfg.breastSize = parseFloatFn(value); return true; }
		if (field == "xOffset")            { cfg.xOffset = parseFloatFn(value); return true; }
		if (field == "yOffset")            { cfg.yOffset = parseFloatFn(value); return true; }
		if (field == "zOffset")            { cfg.zOffset = parseFloatFn(value); return true; }
		if (field == "cleavage")           { cfg.cleavage = parseFloatFn(value); return true; }
		if (field == "physics")            { cfg.physicsEnabled = (value == "true"); return true; }
		if (field == "uniboob")            { cfg.uniboob = (value == "true"); return true; }
		if (field == "bounce")             { cfg.bounceMultiplier = parseFloatFn(value); return true; }
		if (field == "floppy")             { cfg.floppiness = parseFloatFn(value); return true; }
		if (field == "breathing")          { cfg.breathingAnimation = (value == "true"); return true; }
		if (field == "showInArmor")        { cfg.showInArmor = (value == "true"); return true; }
		if (field == "overrideArmorPhys")  { cfg.overrideArmorPhysics = (value == "true"); return true; }
		if (field == "hurtSounds")         { cfg.femaleHurtSounds = (value == "true"); return true; }
		if (field == "voicePitch")         { cfg.voicePitch = parseFloatFn(value); return true; }
		if (field == "otherPlayers")       { cfg.applyToOtherPlayers = (value == "true"); return true; }
		return false;
	}

	template <typename Writer>
	void writeGenderConfigKeys(Writer &w, const char *prefix, const PlayerGenderConfig &cfg)
	{
		w << prefix << "gender:" << static_cast<int_t>(cfg.gender) << "\n";
		w << prefix << "size:" << cfg.breastSize << "\n";
		w << prefix << "xOffset:" << cfg.xOffset << "\n";
		w << prefix << "yOffset:" << cfg.yOffset << "\n";
		w << prefix << "zOffset:" << cfg.zOffset << "\n";
		w << prefix << "cleavage:" << cfg.cleavage << "\n";
		w << prefix << "physics:" << (cfg.physicsEnabled ? "true" : "false") << "\n";
		w << prefix << "uniboob:" << (cfg.uniboob ? "true" : "false") << "\n";
		w << prefix << "bounce:" << cfg.bounceMultiplier << "\n";
		w << prefix << "floppy:" << cfg.floppiness << "\n";
		w << prefix << "breathing:" << (cfg.breathingAnimation ? "true" : "false") << "\n";
		w << prefix << "showInArmor:" << (cfg.showInArmor ? "true" : "false") << "\n";
		w << prefix << "overrideArmorPhys:" << (cfg.overrideArmorPhysics ? "true" : "false") << "\n";
		w << prefix << "hurtSounds:" << (cfg.femaleHurtSounds ? "true" : "false") << "\n";
		w << prefix << "voicePitch:" << cfg.voicePitch << "\n";
		w << prefix << "otherPlayers:" << (cfg.applyToOtherPlayers ? "true" : "false") << "\n";
	}

	void insertGenderKnownKeys(std::unordered_set<std::string> &knownKeys, const char *prefix)
	{
		static const char *const kFields[] = {
			"gender", "size", "xOffset", "yOffset", "zOffset", "cleavage",
			"physics", "uniboob", "bounce", "floppy", "breathing",
			"showInArmor", "overrideArmorPhys", "hurtSounds", "voicePitch", "otherPlayers"
		};
		for (const char *f : kFields)
			knownKeys.insert(std::string(prefix) + f);
	}
}

void GameSettings::loadOptions()
{
	bool loadedLegacyGuiScaleRestore = false;
	// The unified Legacy GUI toggle is persisted under its own key. Files from
	// older versions only carry the retired split legacyCrafting/legacyCreative
	// switches (or neither), so they are migrated to enabled once.
	bool loadedLegacyInGameGui = false;
	bool loadedLegacyInGameGuiValue = true;
#if PLATFORM_PS2
	// Collected verbatim and applied after the loop (order-independent, like
	// the performanceMode/unlockFps invariant below); a future ps2TuningVersion
	// is ignored wholesale by ps2TuningLoadFromOptionPairs.
	std::vector<std::pair<std::string, std::string>> ps2TuningPairs;
#endif
	std::vector<unsigned char> optionBytes;
	if (PlatformStorage::readFile(optionsFile, optionBytes))
	{
		const std::string optionText(optionBytes.begin(), optionBytes.end());
		std::string s;
		#ifdef PS2_PLATFORM
		std::size_t optionPosition = 0;
		while (nextOptionLine(optionText, optionPosition, s))
			#else
			std::istringstream bufferedreader(optionText);
		while (std::getline(bufferedreader, s))
			#endif
		{
			try
			{
				const std::size_t separator = s.find(':');
				if (separator == std::string::npos)
					continue;
				const std::string key = s.substr(0, separator);
				std::string value = s.substr(separator + 1);
				if (!value.empty() && value.back() == '\r')
					value.pop_back();
				if (key == "music")
					musicVolume = parseFloat(value);
				if (key == "sound")
					soundVolume = parseFloat(value);
				if (key == "mouseSensitivity")
					mouseSensitivity = parseFloat(value);
				if (key == "fov")
					fovSetting = parseFloat(value);
				if (key == "invertYMouse")
					invertMouse = value == "true";
				if (key == "viewDistance")
				{
					renderDistance = platformGameSettingsClampRenderDistance(parseIntJava(value));
					// The vanilla key only carries the 0..3 tier; the fine distance
					// is the authoritative value on fixed-grid backends, so it is
					// snapped onto the platform ladder here (the ofRenderDistanceFine
					// line below overrides it when options.txt carries one).
					ofRenderDistanceFine = platformGameSettingsClampFineRenderDistance(
						JavaArithmetic::intShl(32, JavaArithmetic::intSub(3, renderDistance)));
				}
				if (key == "guiScale")
					guiScale = parseIntJava(value);
				if (key == "particles")
					particleSetting = parseIntJava(value);
				if (key == "bobView")
					viewBobbing = value == "true";
				if (key == "anaglyph3d")
					anaglyph = platformGameSettingsAnaglyphValue(anaglyph, value == "true");
				if (key == "advancedOpengl")
					advancedOpengl = value == "true";
				if (key == "fpsLimit")
					limitFramerate = parseIntJava(value);
				if (key == "difficulty")
					difficulty = parseIntJava(value);
				if (key == "fancyGraphics")
					fancyGraphics = value == "true";
				if (key == "ao")
					ambientOcclusion = value == "true";
				if (key == "skin")
					skin = value;
				if (key == "lastServer")
					lastServer = value;
				if (key == "lang" && !value.empty())
					language = value;
				if (key == "playerName" && !value.empty())
					playerName = value;
				if (key == "serverVersion")
					serverVersion = ProtocolVersions::resolveSupported(parseIntJava(value));
				if (key == "selectedSkin" && !value.empty())
				{
					selectedSkin = value;
					SkinManager::setSelectedSkinId(value);
				}
				if (key == "selectedSkinP2" && !value.empty())
				{
					selectedSkinP2 = value;
					SkinManager::setSelectedSkinIdP2(value);
				}
				{
					auto parseFn = [this](const std::string &v) { return this->parseFloat(v); };
					loadGenderConfigKey(genderConfigP1, "genderP1_", key, value, parseFn);
					loadGenderConfigKey(genderConfigP2, "genderP2_", key, value, parseFn);
				}
				if (key == "legacyUI")
					legacyUI = value == "true";
				// OCH 112.0: the New Heritage title is retired. Any old
				// "newMainMenu:true" is ignored here and overwritten with
				// false on the next save.
				if (key == "performanceMode")
					performanceMode = value == "true";
				if (key == "unlockFps")
					unlockFps = value == "true";
#if PLATFORM_PS2
				if (key.compare(0, 9, "ps2Tuning") == 0)
					ps2TuningPairs.emplace_back(key, value);
#endif
				if (key == "welcome101Seen")
					welcome101Seen = value == "true";
				if (key == "legacyLook")
					legacyLook = value == "true";
				if (key == "paperDoll")
					paperDoll = value == "true";
				if (key == "autoJump")
					autoJump = value == "true";
				if (key == "showCoordinates")
					showCoordinates = value == "true";
				if (key == "pocketOptimizations")
					pocketOptimizations = value == "true";
				if (key == "dynamicLights")
					dynamicLights = value == "true";
				if (key == "legacyInGameGui")
				{
					loadedLegacyInGameGui = true;
					loadedLegacyInGameGuiValue = value == "true";
				}
				if (key == "legacyCrafting")
					legacyCrafting = value == "true";
				if (key == "legacyCreative")
					legacyCreative = value == "true";
				if (key == "legacyGuiScaleRestore")
				{
					legacyGuiScaleRestore = parseIntJava(value);
					loadedLegacyGuiScaleRestore = true;
				}
				if (key == "alternativeControllerLayout" || key == "wiiAlternativeControls")
					alternativeControllerLayout = value == "true";
				if (key == "faceButtonCamera")
					faceButtonCamera = value == "true";
				if (key == "touchMap")
					touchMap = value == "true";
				if (key == "touchCoords")
					touchCoords = value == "true";
				if (key == "touchHudSwap")
					touchHudSwap = value == "true";
				if (key == "autoJump")
					autoJump = value == "true";
				if (key == "pocketTouch")
					pocketTouch = value == "true";
				if (key == "toggleShift")
					toggleShift = value == "true";
				if (key == "controllerDeadzone" || key == "wiiStickDeadzone")
					controllerDeadzone = Config::limit(parseFloat(value), 0.05f, 0.35f);
				platformGameSettingsLoadOption(*this, key, value);
				#if PLATFORM_HAS_ASPECT_RATIO_OPTION
				if (key == "widescreen" || key == "aspectRatio" ||
					key == "options.aspectRatio" || key == "options.aspectratio")
					widescreen = value == "true";
				#endif
				if (key == "splitscreenVertical")
					splitscreenVertical = (value == "true");
				if (key == "originalTitleLogo")
					originalTitleLogo = (value == "true");
				for (int_t i = 0; i < (int_t)keyBindings.size(); i++)
				{
					if (key == "key_" + keyBindings[i]->keyDescription)
						keyBindings[i]->keyCode = parseIntJava(value);
				}
				// --- OptiFine (mipmaps excluded) ---
				if (key == "ofFogFancy")
					ofFogFancy = value == "true";
				if (key == "ofFogOff")
					ofFogOff = value == "true";
				if (key == "ofFogStart")
				{
					ofFogStart = parseFloat(value);
					if (ofFogStart < 0.2f)
						ofFogStart = 0.2f;
					if (ofFogStart > 0.81f)
						ofFogStart = 0.8f;
				}
				if (key == "ofLoadFar")
					ofLoadFar = value == "true";
				if (key == "ofPreloadedChunks")
					ofPreloadedChunks = Config::limit((int_t)parseIntJava(value), 0, 8);
				if (key == "ofOcclusionFancy")
					ofOcclusionFancy = value == "true";
				if (key == "ofSmoothFps")
					ofSmoothFps = value == "true";
				if (key == "ofSmoothInput")
					ofSmoothInput = value == "true";
				if (key == "ofBrightness")
					ofBrightness = Config::limit(parseFloat(value), 0.0f, 1.0f);
				if (key == "ofAoLevel")
				{
					ofAoLevel = Config::limit(parseFloat(value), 0.0f, 1.0f);
					ambientOcclusion = (ofAoLevel > 0.0f);
				}
				if (key == "ofClouds")
					ofClouds = Config::limit((int_t)parseIntJava(value), 0, 3);
				if (key == "ofCloudsHeight")
					ofCloudsHeight = Config::limit(parseFloat(value), 0.0f, 1.0f);
				if (key == "ofTrees")
					ofTrees = Config::limit((int_t)parseIntJava(value), 0, 2);
				if (key == "ofGrass")
					ofGrass = Config::limit((int_t)parseIntJava(value), 0, 2);
				if (key == "ofRain")
					ofRain = Config::limit((int_t)parseIntJava(value), 0, 3);
				if (key == "ofWater")
					ofWater = Config::limit((int_t)parseIntJava(value), 0, 3);
				if (key == "ofAnimatedWater")
					ofAnimatedWater = Config::limit((int_t)parseIntJava(value), 0, 2);
				if (key == "ofAnimatedLava")
					ofAnimatedLava = Config::limit((int_t)parseIntJava(value), 0, 2);
				if (key == "ofAnimatedFire")
					ofAnimatedFire = value == "true";
				if (key == "ofAnimatedPortal")
					ofAnimatedPortal = value == "true";
				if (key == "ofAnimatedRedstone")
					ofAnimatedRedstone = value == "true";
				if (key == "ofAnimatedExplosion")
					ofAnimatedExplosion = value == "true";
				if (key == "ofAnimatedFlame")
					ofAnimatedFlame = value == "true";
				if (key == "ofAnimatedSmoke")
					ofAnimatedSmoke = value == "true";
				if (key == "ofFastDebugInfo")
					ofFastDebugInfo = value == "true";
				if (key == "ofAutoSaveTicks")
					ofAutoSaveTicks = Config::limit((int_t)parseIntJava(value), 40, 40000);
				if (key == "ofBetterGrass")
					ofBetterGrass = Config::limit((int_t)parseIntJava(value), 1, 3);
				if (key == "ofWeather")
					ofWeather = value == "true";
				if (key == "ofSky")
					ofSky = value == "true";
				if (key == "ofStars")
					ofStars = value == "true";
				if (key == "ofChunkUpdates")
					ofChunkUpdates = Config::limit((int_t)parseIntJava(value), 1, 5);
				if (key == "ofChunkUpdatesDynamic")
					ofChunkUpdatesDynamic = value == "true";
				if (key == "ofFarView")
					ofFarView = value == "true";
				if (key == "ofTime")
					ofTime = Config::limit((int_t)parseIntJava(value), 0, 2);
				if (key == "ofClearWater")
				{
					ofClearWater = value == "true";
					updateWaterOpacity();
				}
				if (key == "ofSunMoon")
					ofSunMoon = value == "true";
				if (key == "ofDepthFog")
					ofDepthFog = value == "true";
				if (key == "ofProfiler")
					ofProfiler = value == "true";
				if (key == "ofBetterSnow")
					ofBetterSnow = value == "true";
				if (key == "ofOpaqueIce")
					ofOpaqueIce = value == "true";
				if (key == "ofSwampColors")
					ofSwampColors = value == "true";
				if (key == "ofSmoothBiomes")
					ofSmoothBiomes = value == "true";
				if (key == "ofRandomMobs")
					ofRandomMobs = value == "true";
				if (key == "ofCustomColors")
					ofCustomColors = value == "true";
				if (key == "ofConnectedTextures")
					ofConnectedTextures = Config::limit((int_t)parseIntJava(value), 1, 3);
				if (key == "ofNaturalTextures")
					ofNaturalTextures = value == "true";
				if (key == "ofMipmapLevel")
					ofMipmapLevel = Config::limit((int_t)parseIntJava(value), 0, 4);
				if (key == "ofMipmapLinear")
					ofMipmapLinear = value == "true";
				if (key == "ofAaLevel")
					ofAaLevel = Config::limit((int_t)parseIntJava(value), 0, 16);
				if (key == "ofAfLevel")
					ofAfLevel = Config::limit((int_t)parseIntJava(value), 1, 16);
				if (key == "ofCustomFonts")
					ofCustomFonts = value == "true";
				if (key == "ofRenderDistanceFine")
					ofRenderDistanceFine = platformViewDistanceClampFine((int_t)parseIntJava(value));
				if (key == "ofVoidParticles")
					ofVoidParticles = value == "true";
				if (key == "ofWaterParticles")
					ofWaterParticles = value == "true";
				if (key == "ofRainSplash")
					ofRainSplash = value == "true";
				if (key == "ofPortalParticles")
					ofPortalParticles = value == "true";
				if (key == "ofDrippingWaterLava")
					ofDrippingWaterLava = value == "true";
				if (key == "ofAnimatedTerrain")
					ofAnimatedTerrain = value == "true";
				if (key == "ofAnimatedItems")
					ofAnimatedItems = value == "true";
				if (key == "ofAnimatedTextures")
					ofAnimatedTextures = value == "true";
#if PLATFORM_PC
				if (key == "focusOn")
					focusOn = Config::limit(parseIntJava(value), 0, 2);
				if (key == "multiGpu")
					multiGpu = Config::limit(parseIntJava(value), 0, 1);
				if (key == "discordRichPresence")
					discordRichPresence = value == "true";
#endif
			}
			catch (...)
			{
				MC_LOG_WARN("settings", "Skipping bad option: %s\n", s.c_str());
			}
		}
	}

	legacyGuiScaleRestore = legacyUiRestoreScaleAfterLoad(
		legacyUI, guiScale, loadedLegacyGuiScaleRestore, legacyGuiScaleRestore);
	guiScale = legacyUiEffectiveGuiScale(legacyUI, legacyGuiScaleRestore);

	#if defined(CTR_PLATFORM)
	// The input layer polls before any screen exists; the loaded toggle has
	// to reach it immediately so the first frame of gameplay already honours
	// it.
	dsInputSetFaceButtonCamera(faceButtonCamera);
	// Same reason as the camera toggle: the pad gestures read this per
	// contact, so the loaded value has to be in the input layer before the
	// first touch of the session.
	dsInputSetPocketTouch(pocketTouch);
	#endif

	if (particleSetting < 0 || particleSetting > 2)
		particleSetting = 0;
	fovSetting = Config::limit(fovSetting, 0.0f, 1.0f);

	ofRenderDistanceFine = platformViewDistanceClampFine(ofRenderDistanceFine);
#if PLATFORM_PS2
	// Invariants, independent of key order in options.txt:
	//   - Performance Mode pins the effective distance to rung 2 (32 blocks).
	//   - the 30 FPS unlock only exists while Performance Mode is enabled.
	unlockFps = unlockFps && performanceMode;
	if (performanceMode)
	{
		if (ofRenderDistanceFine > PS2_PERFORMANCE_FINE_BLOCKS)
		{
			ofRenderDistanceFine = PS2_PERFORMANCE_FINE_BLOCKS;
			platformGameSettingsUpdateRenderDistanceFromFine(ofRenderDistanceFine, renderDistance);
		}
	}
#endif
	// Unified Legacy in-game GUI toggle. New files carry legacyInGameGui and
	// keep an explicit OFF choice. Older files (including the retired split
	// legacyCrafting/legacyCreative keys) auto-enable it on first launch.
	if (loadedLegacyInGameGui)
	{
		legacyCrafting = loadedLegacyInGameGuiValue;
		legacyCreative = loadedLegacyInGameGuiValue;
	}
	else
	{
		legacyCrafting = true;
		legacyCreative = true;
	}
	genderConfigP1.clamp();
	genderConfigP2.clamp();
	platformGameSettingsFinalizeLoad(*this);
	PlatformUserSettings::setControllerDeadzone(controllerDeadzone);
#if PLATFORM_PS2
	// Applied before any world exists (same point where controllerDeadzone
	// reaches Ps2AnalogFilter). Unknown/future/corrupt values fall back to
	// the compiled defaults inside the pure loader.
	{
		Ps2TuningProfile ps2Profile;
		ps2TuningLoadFromOptionPairs(ps2Profile, ps2TuningPairs);
		// One-time migration: a save from before the Target FPS stop ladder
		// carries unlockFps=true; fold it into the Uncapped stop and clear
		// the legacy key so it never re-fires over a manual Target FPS.
		if (unlockFps)
		{
			ps2Profile.targetFps = 0;
			Ps2TuningProfilePolicy::sanitize(ps2Profile);
			unlockFps = false;
		}
		Ps2TuningRuntime::setProfile(ps2Profile);
	}
#endif
#if PLATFORM_PC
	PcFocusOn::setActiveFocusMode(focusOn);
	// CUDA acceleration is always enabled when an NVIDIA GPU is present,
	// independent of the Focus On mode.
	PcCudaAccelerator::ensureCudaEnabled();
	PcMultiGpuDetector::initialize();
	PcMultiGpuDetector::setEnabled(multiGpu != 0);
	// Optional and PC-only: the terrain-noise kernels use the same CPU fallback
	// whenever the ICD, a GPU, or fp64 support is missing.
	PcOpenClAccelerator::initialize();
	DiscordRichPresence::setEnabled(discordRichPresence);
#endif
	syncKeyBindingsToPlatform();
	syncControllerBindingsToPlatform();

	// Minecraft::start creates Session before GameSettings. Apply the persisted
	// offline name after options.txt has been read so the next handshake uses it.
	if (mc != nullptr && mc->session != nullptr)
		mc->session->username = playerName;
	// A signed-in Microsoft account wins over the offline name: online-mode
	// servers (and their auth proxies) expect the profile name. Null-safe
	// without a session or an account.
	MicrosoftAccounts::applyToSession(mc != nullptr ? mc->session : nullptr);
}

float GameSettings::parseFloat(const std::string &s)
{
	if (s == "true")
		return 1.0f;
	if (s == "false")
		return 0.0f;

	// Float.parseFloat is locale-independent and rejects trailing garbage.
	const std::string value = String::trimJava(s);
	if (value.empty())
		throw std::invalid_argument("empty float");
	float result = 0.0f;
	#ifdef PS2_PLATFORM
	if (!CompactNumberFormat::parseFloatExact(value, result))
		throw std::invalid_argument("invalid float");
	#else
	std::istringstream in(value);
	in.imbue(std::locale::classic());
	in >> std::noskipws >> result;
	if (!in || in.peek() != std::char_traits<char>::eof())
		throw std::invalid_argument("invalid float");
	#endif
	return result;
}

void GameSettings::saveOptions()
{
	std::unordered_set<std::string> knownKeys = {
		"music", "sound", "invertYMouse", "mouseSensitivity", "fov", "viewDistance",
		"guiScale", "particles", "bobView", "anaglyph3d", "advancedOpengl", "fpsLimit",
		"difficulty", "fancyGraphics", "ao", "skin", "lastServer", "lang", "playerName", "serverVersion", "selectedSkin", "selectedSkinP2", "legacyUI", "newMainMenu", "performanceMode", "unlockFps", "newMainMenuDefault101", "welcome101Seen",
		"legacyLook", "paperDoll", "legacyInGameGui", "legacyCrafting", "legacyCreative", "autoJump", "showCoordinates", "pocketOptimizations", "dynamicLights", "toggleShift", "legacyGuiScaleRestore", "originalTitleLogo",
		"alternativeControllerLayout", "wiiAlternativeControls", "controllerDeadzone", "wiiStickDeadzone",
		#if defined(CTR_PLATFORM)
		"faceButtonCamera", "touchMap", "touchCoords", "touchHudSwap", "pocketTouch",
		#endif
		"ofFogFancy", "ofFogOff", "ofFogStart", "ofLoadFar", "ofPreloadedChunks", "ofOcclusionFancy",
		"ofSmoothFps", "ofSmoothInput", "ofBrightness", "ofAoLevel", "ofClouds",
		"ofCloudsHeight", "ofTrees", "ofGrass", "ofRain", "ofWater",
		"ofAnimatedWater", "ofAnimatedLava", "ofAnimatedFire", "ofAnimatedPortal",
		"ofAnimatedRedstone", "ofAnimatedExplosion", "ofAnimatedFlame",
		"ofAnimatedSmoke", "ofFastDebugInfo", "ofAutoSaveTicks", "ofBetterGrass",
		"ofWeather", "ofSky", "ofStars", "ofChunkUpdates", "ofChunkUpdatesDynamic",
		"ofFarView", "ofTime", "ofClearWater", "ofSunMoon", "ofDepthFog",
		"ofProfiler", "ofBetterSnow", "ofOpaqueIce", "ofSwampColors", "ofSmoothBiomes", "ofRandomMobs", "ofCustomColors", "ofConnectedTextures", "ofNaturalTextures",
		"ofMipmapLevel", "ofMipmapLinear", "ofAaLevel", "ofAfLevel", "ofCustomFonts", "ofRenderDistanceFine",
		"ofVoidParticles", "ofWaterParticles", "ofRainSplash", "ofPortalParticles",
		"ofDrippingWaterLava", "ofAnimatedTerrain", "ofAnimatedItems", "ofAnimatedTextures"
	};
#if PLATFORM_PC
	knownKeys.insert("focusOn");
	knownKeys.insert("multiGpu");
	knownKeys.insert("discordRichPresence");
#endif
#if PLATFORM_PS2
	for (const auto &kv : ps2TuningToOptionPairs(ps2TuningCompiledDefaults()))
		knownKeys.insert(kv.first);
#endif
	#if PLATFORM_HAS_ASPECT_RATIO_OPTION
	knownKeys.insert("widescreen");
	knownKeys.insert("aspectRatio");
	knownKeys.insert("options.aspectRatio");
	knownKeys.insert("options.aspectratio");
	#endif
	insertGenderKnownKeys(knownKeys, "genderP1_");
	insertGenderKnownKeys(knownKeys, "genderP2_");
	genderConfigP1.clamp();
	genderConfigP2.clamp();
	knownKeys.insert("splitscreenVertical");
	platformGameSettingsAddKnownKeys(knownKeys);
	for (KeyBinding *binding : keyBindings)
		knownKeys.insert("key_" + binding->keyDescription);

	std::vector<std::string> preservedLines;
	std::vector<unsigned char> existingBytes;
	if (PlatformStorage::readFile(optionsFile, existingBytes))
	{
		const std::string existingText(existingBytes.begin(), existingBytes.end());
		std::string line;
		#ifdef PS2_PLATFORM
		std::size_t existingPosition = 0;
		while (nextOptionLine(existingText, existingPosition, line))
			#else
			std::istringstream existing(existingText);
		while (std::getline(existing, line))
			#endif
		{
			const std::size_t pos = line.find(':');
			if (pos == std::string::npos || knownKeys.find(line.substr(0, pos)) == knownKeys.end())
				preservedLines.push_back(line);
		}
	}

	#ifdef PS2_PLATFORM
	Ps2OptionWriter printwriter;
	#else
	std::ostringstream printwriter;
	printwriter.imbue(std::locale::classic());
	#endif
	for (const std::string &line : preservedLines)
		printwriter << line << "\n";

	printwriter << "music:" << musicVolume << "\n";
	printwriter << "sound:" << soundVolume << "\n";
	printwriter << "invertYMouse:" << (invertMouse ? "true" : "false") << "\n";
	printwriter << "mouseSensitivity:" << mouseSensitivity << "\n";
	printwriter << "fov:" << fovSetting << "\n";
	printwriter << "viewDistance:" << renderDistance << "\n";
	printwriter << "guiScale:" << guiScale << "\n";
	printwriter << "particles:" << particleSetting << "\n";
	printwriter << "bobView:" << (viewBobbing ? "true" : "false") << "\n";
	printwriter << "anaglyph3d:" << (anaglyph ? "true" : "false") << "\n";
	printwriter << "advancedOpengl:" << (advancedOpengl ? "true" : "false") << "\n";
	printwriter << "fpsLimit:" << limitFramerate << "\n";
	printwriter << "difficulty:" << difficulty << "\n";
	printwriter << "fancyGraphics:" << (fancyGraphics ? "true" : "false") << "\n";
	printwriter << "ao:" << (ambientOcclusion ? "true" : "false") << "\n";
	printwriter << "skin:" << skin << "\n";
	printwriter << "lastServer:" << lastServer << "\n";
	printwriter << "lang:" << language << "\n";
	printwriter << "playerName:" << playerName << "\n";
	printwriter << "serverVersion:" << serverVersion << "\n";
	printwriter << "selectedSkin:" << selectedSkin << "\n";
	printwriter << "selectedSkinP2:" << selectedSkinP2 << "\n";
	writeGenderConfigKeys(printwriter, "genderP1_", genderConfigP1);
	writeGenderConfigKeys(printwriter, "genderP2_", genderConfigP2);
	printwriter << "legacyUI:" << (legacyUI ? "true" : "false") << "\n";
	printwriter << "newMainMenu:false\n";
	printwriter << "performanceMode:" << (performanceMode ? "true" : "false") << "\n";
	printwriter << "unlockFps:" << (unlockFps && performanceMode ? "true" : "false") << "\n";
#if PLATFORM_PS2
	for (const auto &kv : ps2TuningToOptionPairs(Ps2TuningRuntime::profile()))
		printwriter << kv.first << ":" << kv.second << "\n";
#endif
	printwriter << "welcome101Seen:" << (welcome101Seen ? "true" : "false") << "\n";
	printwriter << "legacyLook:" << (legacyLook ? "true" : "false") << "\n";
	printwriter << "paperDoll:" << (paperDoll ? "true" : "false") << "\n";
	printwriter << "autoJump:" << (autoJump ? "true" : "false") << "\n";
	printwriter << "showCoordinates:" << (showCoordinates ? "true" : "false") << "\n";
	printwriter << "pocketOptimizations:" << (pocketOptimizations ? "true" : "false") << "\n";
	printwriter << "dynamicLights:" << (dynamicLights ? "true" : "false") << "\n";
	printwriter << "legacyInGameGui:" << (legacyInGameGui() ? "true" : "false") << "\n";
	printwriter << "legacyCrafting:" << (legacyCrafting ? "true" : "false") << "\n";
	printwriter << "legacyCreative:" << (legacyCreative ? "true" : "false") << "\n";
	printwriter << "legacyGuiScaleRestore:" << legacyGuiScaleRestore << "\n";
	printwriter << "alternativeControllerLayout:" << (alternativeControllerLayout ? "true" : "false") << "\n";
	printwriter << "controllerDeadzone:" << controllerDeadzone << "\n";
	printwriter << "originalTitleLogo:" << (originalTitleLogo ? "true" : "false") << "\n";
	printwriter << "toggleShift:" << (toggleShift ? "true" : "false") << "\n";
	#if defined(CTR_PLATFORM)
	printwriter << "faceButtonCamera:" << (faceButtonCamera ? "true" : "false") << "\n";
	printwriter << "touchMap:" << (touchMap ? "true" : "false") << "\n";
	printwriter << "touchCoords:" << (touchCoords ? "true" : "false") << "\n";
	printwriter << "touchHudSwap:" << (touchHudSwap ? "true" : "false") << "\n";
	printwriter << "pocketTouch:" << (pocketTouch ? "true" : "false") << "\n";
	#endif
	#ifndef PS2_PLATFORM
	platformGameSettingsWriteOptions(*this, printwriter);
	#endif
	#if PLATFORM_HAS_ASPECT_RATIO_OPTION
	printwriter << "widescreen:" << (widescreen ? "true" : "false") << "\n";
	#endif
	printwriter << "splitscreenVertical:" << (splitscreenVertical ? "true" : "false") << "\n";
	for (int_t i = 0; i < (int_t)keyBindings.size(); i++)
		printwriter << "key_" << keyBindings[i]->keyDescription << ":" << keyBindings[i]->keyCode << "\n";
	// --- OptiFine (mipmaps excluded) ---
	printwriter << "ofFogFancy:" << (ofFogFancy ? "true" : "false") << "\n";
	printwriter << "ofFogOff:" << (ofFogOff ? "true" : "false") << "\n";
	printwriter << "ofFogStart:" << ofFogStart << "\n";
	printwriter << "ofLoadFar:" << (ofLoadFar ? "true" : "false") << "\n";
	printwriter << "ofPreloadedChunks:" << ofPreloadedChunks << "\n";
	printwriter << "ofOcclusionFancy:" << (ofOcclusionFancy ? "true" : "false") << "\n";
	printwriter << "ofSmoothFps:" << (ofSmoothFps ? "true" : "false") << "\n";
	printwriter << "ofSmoothInput:" << (ofSmoothInput ? "true" : "false") << "\n";
	printwriter << "ofBrightness:" << ofBrightness << "\n";
	printwriter << "ofAoLevel:" << ofAoLevel << "\n";
	printwriter << "ofClouds:" << ofClouds << "\n";
	printwriter << "ofCloudsHeight:" << ofCloudsHeight << "\n";
	printwriter << "ofTrees:" << ofTrees << "\n";
	printwriter << "ofGrass:" << ofGrass << "\n";
	printwriter << "ofRain:" << ofRain << "\n";
	printwriter << "ofWater:" << ofWater << "\n";
	printwriter << "ofAnimatedWater:" << ofAnimatedWater << "\n";
	printwriter << "ofAnimatedLava:" << ofAnimatedLava << "\n";
	printwriter << "ofAnimatedFire:" << (ofAnimatedFire ? "true" : "false") << "\n";
	printwriter << "ofAnimatedPortal:" << (ofAnimatedPortal ? "true" : "false") << "\n";
	printwriter << "ofAnimatedRedstone:" << (ofAnimatedRedstone ? "true" : "false") << "\n";
	printwriter << "ofAnimatedExplosion:" << (ofAnimatedExplosion ? "true" : "false") << "\n";
	printwriter << "ofAnimatedFlame:" << (ofAnimatedFlame ? "true" : "false") << "\n";
	printwriter << "ofAnimatedSmoke:" << (ofAnimatedSmoke ? "true" : "false") << "\n";
	printwriter << "ofFastDebugInfo:" << (ofFastDebugInfo ? "true" : "false") << "\n";
	printwriter << "ofAutoSaveTicks:" << ofAutoSaveTicks << "\n";
	printwriter << "ofBetterGrass:" << ofBetterGrass << "\n";
	printwriter << "ofWeather:" << (ofWeather ? "true" : "false") << "\n";
	printwriter << "ofSky:" << (ofSky ? "true" : "false") << "\n";
	printwriter << "ofStars:" << (ofStars ? "true" : "false") << "\n";
	printwriter << "ofChunkUpdates:" << ofChunkUpdates << "\n";
	printwriter << "ofChunkUpdatesDynamic:" << (ofChunkUpdatesDynamic ? "true" : "false") << "\n";
	printwriter << "ofFarView:" << (ofFarView ? "true" : "false") << "\n";
	printwriter << "ofTime:" << ofTime << "\n";
	printwriter << "ofClearWater:" << (ofClearWater ? "true" : "false") << "\n";
	printwriter << "ofSunMoon:" << (ofSunMoon ? "true" : "false") << "\n";
	printwriter << "ofDepthFog:" << (ofDepthFog ? "true" : "false") << "\n";
	printwriter << "ofProfiler:" << (ofProfiler ? "true" : "false") << "\n";
	printwriter << "ofBetterSnow:" << (ofBetterSnow ? "true" : "false") << "\n";
	printwriter << "ofOpaqueIce:" << (ofOpaqueIce ? "true" : "false") << "\n";
	printwriter << "ofSwampColors:" << (ofSwampColors ? "true" : "false") << "\n";
	printwriter << "ofSmoothBiomes:" << (ofSmoothBiomes ? "true" : "false") << "\n";
	printwriter << "ofRandomMobs:" << (ofRandomMobs ? "true" : "false") << "\n";
	printwriter << "ofCustomColors:" << (ofCustomColors ? "true" : "false") << "\n";
	printwriter << "ofConnectedTextures:" << ofConnectedTextures << "\n";
	printwriter << "ofNaturalTextures:" << (ofNaturalTextures ? "true" : "false") << "\n";
	printwriter << "ofMipmapLevel:" << ofMipmapLevel << "\n";
	printwriter << "ofMipmapLinear:" << (ofMipmapLinear ? "true" : "false") << "\n";
	printwriter << "ofAaLevel:" << ofAaLevel << "\n";
	printwriter << "ofAfLevel:" << ofAfLevel << "\n";
	printwriter << "ofCustomFonts:" << (ofCustomFonts ? "true" : "false") << "\n";
	printwriter << "ofRenderDistanceFine:" << ofRenderDistanceFine << "\n";
	printwriter << "ofVoidParticles:" << (ofVoidParticles ? "true" : "false") << "\n";
	printwriter << "ofWaterParticles:" << (ofWaterParticles ? "true" : "false") << "\n";
	printwriter << "ofRainSplash:" << (ofRainSplash ? "true" : "false") << "\n";
	printwriter << "ofPortalParticles:" << (ofPortalParticles ? "true" : "false") << "\n";
	printwriter << "ofDrippingWaterLava:" << (ofDrippingWaterLava ? "true" : "false") << "\n";
	printwriter << "ofAnimatedTerrain:" << (ofAnimatedTerrain ? "true" : "false") << "\n";
	printwriter << "ofAnimatedItems:" << (ofAnimatedItems ? "true" : "false") << "\n";
	printwriter << "ofAnimatedTextures:" << (ofAnimatedTextures ? "true" : "false") << "\n";
#if PLATFORM_PC
	printwriter << "focusOn:" << focusOn << "\n";
	printwriter << "multiGpu:" << multiGpu << "\n";
	printwriter << "discordRichPresence:" << (discordRichPresence ? "true" : "false") << "\n";
#endif

	const std::string output = printwriter.str();
	bool saved = false;
	if (PlatformStorage::supportsAtomicRename())
	{
		const std::string temporaryFile = optionsFile + ".tmp";
		if (PlatformStorage::writeFile(temporaryFile, output.data(), output.size()))
		{
			saved = PlatformStorage::renameFile(temporaryFile, optionsFile);
			if (!saved)
				PlatformStorage::removeFile(temporaryFile);
		}
	}
	if (!saved)
		saved = PlatformStorage::writeFile(optionsFile, output.data(), output.size());
	if (!saved)
		MC_LOG_WARN("settings", "Failed to save options: %s\n", optionsFile.c_str());
}

