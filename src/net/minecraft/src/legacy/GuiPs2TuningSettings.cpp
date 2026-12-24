#include "GuiPs2TuningSettings.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PS2

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "EnumOptions.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "GuiButton.h"
#include "LegacyGuiButton.h"
#include "LegacyMenuHints.h"
#include "LegacyOptionMetrics.h"
#include "LegacyOptionSlider.h"
#include "LegacyOptionState.h"
#include "LegacyOptionStyle.h"
#include "LegacyOptionText.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "net/minecraft/src/UiStrings.h"
#include "platform/Input.h"
#include "platform/PlatformCompat.h"
#include "ps2/tuning/Ps2CoreTuning.h"
#include "ps2/tuning/Ps2TuningRuntime.h"

namespace
{
constexpr int_t BUTTON_RESTORE_DEFAULTS = 700;
constexpr int_t BUTTON_PRESET = 701;
constexpr int_t BUTTON_DONE = 703;
// Control-list indices: Restore, Preset, knobs... (Performance Mode is
// preset-owned state now, not a row; see applyPreset.)
constexpr int_t FIRST_KNOB_CONTROL = 3;
constexpr int_t KNOB_ID_BASE = 1000;
constexpr int_t VISIBLE_KNOB_ROWS = 4;
constexpr long long REPEAT_DELAY_US = 400000;
constexpr long long REPEAT_INTERVAL_US = 90000;
constexpr long long SAVE_THROTTLE_US = 800000;

enum class TuningField
{
    TargetFps,
    ChunkBuildBudgetMs,
    GenerationBudgetUs,
    GenerationFrameBudgetUs,
    PopulateBudgetUs,
    LightingBudgetUs,
    LightingInteractiveBudgetUs,
    LightingUpdatesPerFrame,
    StreamingFrameBudgetUs,
    GenerationStepsPerTick,
    GenerationStepsPerFrame,
    GenerationSourceColumns,
    StructureSourceColumns,
    PopulateStepsPerTick,
    PopulateChunksPerTick,
    ChunkBuildBlocksPerStep,
    ChunkBuildStepUs,
    MaxRendererUpdatesPerFrame,
    RendererUpdateCandidates,
    UrgentMeshBudgetMs,
    MeshRamTargetMiB,
    MeshRamHardMiB,
    MeshRamEmergencyFreeKb,
    MeshTrimSoftPerFrame,
    MeshTrimHardPerFrame,
    GreedyMeshEnabled,
    GreedyMaxMerge,
    GreedySlicesPerStep,
    FaceCullEyeMargin,
    UnderwaterCullDistance,
    MaxChunkUnloadsPerTick,
    MinUnusedTicksBeforeUnload,
    MpChunkPromotionsPerTick,
    MaxParticlesPerLayer,
    RandomDisplayProbes,
    DynamicTextureIntervalTicks,
    EntityRenderRadius,
    PlayerRenderRadius,
    MaxLiveMobs,
    MobSpawnIntervalTicks,
    MobSpawnYBand,
    PathfindBudgetPerTick,
    PathfindMaxNodes,
    WorldgenAnimalGroupMax,
    WorldgenAnimalLiveMax,
    EntityAiNearRadius,
    EntityAiFarRadius,
    EntityAiMidDivisor,
    EntityAiFarDivisor,
    RandomBlockTicksPerChunk,
    RandomTickChunksPerTick,
    FastWorldgen,
    CaveSourceRadius,
    PopWaterSprings,
    PopLavaSprings,
    PopDungeons,
    PopLakes,
    PopTreesMax,
    PopGrassMax,
    PopJungleHugeTrees,
    PopJungleVines,
    PopDirtVeins,
    PopGravelVeins,
    PopSnowPass,
    FlowerAttempts,
    TallGrassAttempts,
    HeightmapAmplitude,
    HeightmapBaseHeight,
    HeightmapSeaLevel,
    HeightmapFreezeTemp,
    NearPlane,
    DepthNearBoost,
    RendererAabbMargin,
    CursorSize,
    TexturePartialUpload,
};

struct KnobDef
{
    TuningField field;
    const char *label;
    float minValue;
    float maxValue;
    float step;
    const char *unit;
    bool isFloat;
};

double tuningFieldValue(const Ps2TuningProfile &p, TuningField f)
{
    switch (f)
    {
    case TuningField::TargetFps: return p.targetFps;
    case TuningField::ChunkBuildBudgetMs: return p.chunkBuildBudgetMs;
    case TuningField::GenerationBudgetUs: return p.generationBudgetUs;
    case TuningField::GenerationFrameBudgetUs: return p.generationFrameBudgetUs;
    case TuningField::PopulateBudgetUs: return p.populateBudgetUs;
    case TuningField::LightingBudgetUs: return p.lightingBudgetUs;
    case TuningField::LightingInteractiveBudgetUs: return p.lightingInteractiveBudgetUs;
    case TuningField::LightingUpdatesPerFrame: return p.lightingUpdatesPerFrame;
    case TuningField::StreamingFrameBudgetUs: return p.streamingFrameBudgetUs;
    case TuningField::GenerationStepsPerTick: return p.generationStepsPerTick;
    case TuningField::GenerationStepsPerFrame: return p.generationStepsPerFrame;
    case TuningField::GenerationSourceColumns: return p.generationSourceColumns;
    case TuningField::StructureSourceColumns: return p.structureSourceColumns;
    case TuningField::PopulateStepsPerTick: return p.populateStepsPerTick;
    case TuningField::PopulateChunksPerTick: return p.populateChunksPerTick;
    case TuningField::ChunkBuildBlocksPerStep: return p.chunkBuildBlocksPerStep;
    case TuningField::ChunkBuildStepUs: return p.chunkBuildStepUs;
    case TuningField::MaxRendererUpdatesPerFrame: return p.maxRendererUpdatesPerFrame;
    case TuningField::RendererUpdateCandidates: return p.rendererUpdateCandidates;
    case TuningField::UrgentMeshBudgetMs: return p.urgentMeshBudgetMs;
    case TuningField::MeshRamTargetMiB: return p.meshRamTargetBytes / 1048576.0;
    case TuningField::MeshRamHardMiB: return p.meshRamHardBytes / 1048576.0;
    case TuningField::MeshRamEmergencyFreeKb: return p.meshRamEmergencyFreeKb;
    case TuningField::MeshTrimSoftPerFrame: return p.meshTrimSoftPerFrame;
    case TuningField::MeshTrimHardPerFrame: return p.meshTrimHardPerFrame;
    case TuningField::GreedyMeshEnabled: return p.greedyMeshEnabled;
    case TuningField::GreedyMaxMerge: return p.greedyMaxMerge;
    case TuningField::GreedySlicesPerStep: return p.greedySlicesPerStep;
    case TuningField::FaceCullEyeMargin: return p.faceCullEyeMargin;
    case TuningField::UnderwaterCullDistance: return p.underwaterCullDistance;
    case TuningField::MaxChunkUnloadsPerTick: return p.maxChunkUnloadsPerTick;
    case TuningField::MinUnusedTicksBeforeUnload: return p.minUnusedTicksBeforeUnload;
    case TuningField::MpChunkPromotionsPerTick: return p.mpChunkPromotionsPerTick;
    case TuningField::MaxParticlesPerLayer: return p.maxParticlesPerLayer;
    case TuningField::RandomDisplayProbes: return p.randomDisplayProbes;
    case TuningField::DynamicTextureIntervalTicks: return p.dynamicTextureIntervalTicks;
    case TuningField::EntityRenderRadius: return p.entityRenderRadius;
    case TuningField::PlayerRenderRadius: return p.playerRenderRadius;
    case TuningField::MaxLiveMobs: return p.maxLiveMobs;
    case TuningField::MobSpawnIntervalTicks: return p.mobSpawnIntervalTicks;
    case TuningField::MobSpawnYBand: return p.mobSpawnYBand;
    case TuningField::PathfindBudgetPerTick: return p.pathfindBudgetPerTick;
    case TuningField::PathfindMaxNodes: return p.pathfindMaxNodes;
    case TuningField::WorldgenAnimalGroupMax: return p.worldgenAnimalGroupMax;
    case TuningField::WorldgenAnimalLiveMax: return p.worldgenAnimalLiveMax;
    case TuningField::EntityAiNearRadius: return p.entityAiNearRadius;
    case TuningField::EntityAiFarRadius: return p.entityAiFarRadius;
    case TuningField::EntityAiMidDivisor: return p.entityAiMidDivisor;
    case TuningField::EntityAiFarDivisor: return p.entityAiFarDivisor;
    case TuningField::RandomBlockTicksPerChunk: return p.randomBlockTicksPerChunk;
    case TuningField::RandomTickChunksPerTick: return p.randomTickChunksPerTick;
    case TuningField::FastWorldgen: return p.fastWorldgen;
    case TuningField::CaveSourceRadius: return p.caveSourceRadius;
    case TuningField::PopWaterSprings: return p.popWaterSprings;
    case TuningField::PopLavaSprings: return p.popLavaSprings;
    case TuningField::PopDungeons: return p.popDungeons;
    case TuningField::PopLakes: return p.popLakes;
    case TuningField::PopTreesMax: return p.popTreesMax;
    case TuningField::PopGrassMax: return p.popGrassMax;
    case TuningField::PopJungleHugeTrees: return p.popJungleHugeTrees;
    case TuningField::PopJungleVines: return p.popJungleVines;
    case TuningField::PopDirtVeins: return p.popDirtVeins;
    case TuningField::PopGravelVeins: return p.popGravelVeins;
    case TuningField::PopSnowPass: return p.popSnowPass;
    case TuningField::FlowerAttempts: return p.flowerAttempts;
    case TuningField::TallGrassAttempts: return p.tallGrassAttempts;
    case TuningField::HeightmapAmplitude: return p.heightmapAmplitude;
    case TuningField::HeightmapBaseHeight: return p.heightmapBaseHeight;
    case TuningField::HeightmapSeaLevel: return p.heightmapSeaLevel;
    case TuningField::HeightmapFreezeTemp: return p.heightmapFreezeTemp;
    case TuningField::NearPlane: return p.nearPlane;
    case TuningField::DepthNearBoost: return p.depthNearBoost;
    case TuningField::RendererAabbMargin: return p.rendererAabbMargin;
    case TuningField::CursorSize: return p.cursorSize;
    case TuningField::TexturePartialUpload: return p.texturePartialUpload;
    }
    return 0.0;
}

void setTuningFieldValue(Ps2TuningProfile &p, TuningField f, double v)
{
    const int iv = static_cast<int>(std::llround(v));
    switch (f)
    {
    case TuningField::TargetFps: p.targetFps = iv; break;
    case TuningField::ChunkBuildBudgetMs: p.chunkBuildBudgetMs = iv; break;
    case TuningField::GenerationBudgetUs: p.generationBudgetUs = iv; break;
    case TuningField::GenerationFrameBudgetUs: p.generationFrameBudgetUs = iv; break;
    case TuningField::PopulateBudgetUs: p.populateBudgetUs = iv; break;
    case TuningField::LightingBudgetUs: p.lightingBudgetUs = iv; break;
    case TuningField::LightingInteractiveBudgetUs: p.lightingInteractiveBudgetUs = iv; break;
    case TuningField::LightingUpdatesPerFrame: p.lightingUpdatesPerFrame = iv; break;
    case TuningField::StreamingFrameBudgetUs: p.streamingFrameBudgetUs = iv; break;
    case TuningField::GenerationStepsPerTick: p.generationStepsPerTick = iv; break;
    case TuningField::GenerationStepsPerFrame: p.generationStepsPerFrame = iv; break;
    case TuningField::GenerationSourceColumns: p.generationSourceColumns = iv; break;
    case TuningField::StructureSourceColumns: p.structureSourceColumns = iv; break;
    case TuningField::PopulateStepsPerTick: p.populateStepsPerTick = iv; break;
    case TuningField::PopulateChunksPerTick: p.populateChunksPerTick = iv; break;
    case TuningField::ChunkBuildBlocksPerStep: p.chunkBuildBlocksPerStep = iv; break;
    case TuningField::ChunkBuildStepUs: p.chunkBuildStepUs = iv; break;
    case TuningField::MaxRendererUpdatesPerFrame: p.maxRendererUpdatesPerFrame = iv; break;
    case TuningField::RendererUpdateCandidates: p.rendererUpdateCandidates = iv; break;
    case TuningField::UrgentMeshBudgetMs: p.urgentMeshBudgetMs = iv; break;
    case TuningField::MeshRamTargetMiB: p.meshRamTargetBytes = static_cast<std::uint32_t>(iv) * 1048576u; break;
    case TuningField::MeshRamHardMiB: p.meshRamHardBytes = static_cast<std::uint32_t>(iv) * 1048576u; break;
    case TuningField::MeshRamEmergencyFreeKb: p.meshRamEmergencyFreeKb = static_cast<std::uint32_t>(iv); break;
    case TuningField::MeshTrimSoftPerFrame: p.meshTrimSoftPerFrame = iv; break;
    case TuningField::MeshTrimHardPerFrame: p.meshTrimHardPerFrame = iv; break;
    case TuningField::GreedyMeshEnabled: p.greedyMeshEnabled = iv; break;
    case TuningField::GreedyMaxMerge: p.greedyMaxMerge = iv; break;
    case TuningField::GreedySlicesPerStep: p.greedySlicesPerStep = iv; break;
    case TuningField::FaceCullEyeMargin: p.faceCullEyeMargin = static_cast<float>(v); break;
    case TuningField::UnderwaterCullDistance: p.underwaterCullDistance = static_cast<float>(v); break;
    case TuningField::MaxChunkUnloadsPerTick: p.maxChunkUnloadsPerTick = iv; break;
    case TuningField::MinUnusedTicksBeforeUnload: p.minUnusedTicksBeforeUnload = iv; break;
    case TuningField::MpChunkPromotionsPerTick: p.mpChunkPromotionsPerTick = iv; break;
    case TuningField::MaxParticlesPerLayer: p.maxParticlesPerLayer = iv; break;
    case TuningField::RandomDisplayProbes: p.randomDisplayProbes = iv; break;
    case TuningField::DynamicTextureIntervalTicks: p.dynamicTextureIntervalTicks = iv; break;
    case TuningField::EntityRenderRadius: p.entityRenderRadius = static_cast<float>(v); break;
    case TuningField::PlayerRenderRadius: p.playerRenderRadius = static_cast<float>(v); break;
    case TuningField::MaxLiveMobs: p.maxLiveMobs = iv; break;
    case TuningField::MobSpawnIntervalTicks: p.mobSpawnIntervalTicks = iv; break;
    case TuningField::MobSpawnYBand: p.mobSpawnYBand = iv; break;
    case TuningField::PathfindBudgetPerTick: p.pathfindBudgetPerTick = iv; break;
    case TuningField::PathfindMaxNodes: p.pathfindMaxNodes = iv; break;
    case TuningField::WorldgenAnimalGroupMax: p.worldgenAnimalGroupMax = iv; break;
    case TuningField::WorldgenAnimalLiveMax: p.worldgenAnimalLiveMax = iv; break;
    case TuningField::EntityAiNearRadius: p.entityAiNearRadius = static_cast<float>(v); break;
    case TuningField::EntityAiFarRadius: p.entityAiFarRadius = static_cast<float>(v); break;
    case TuningField::EntityAiMidDivisor: p.entityAiMidDivisor = iv; break;
    case TuningField::EntityAiFarDivisor: p.entityAiFarDivisor = iv; break;
    case TuningField::RandomBlockTicksPerChunk: p.randomBlockTicksPerChunk = iv; break;
    case TuningField::RandomTickChunksPerTick: p.randomTickChunksPerTick = iv; break;
    case TuningField::FastWorldgen: p.fastWorldgen = iv; break;
    case TuningField::CaveSourceRadius: p.caveSourceRadius = iv; break;
    case TuningField::PopWaterSprings: p.popWaterSprings = iv; break;
    case TuningField::PopLavaSprings: p.popLavaSprings = iv; break;
    case TuningField::PopDungeons: p.popDungeons = iv; break;
    case TuningField::PopLakes: p.popLakes = iv; break;
    case TuningField::PopTreesMax: p.popTreesMax = iv; break;
    case TuningField::PopGrassMax: p.popGrassMax = iv; break;
    case TuningField::PopJungleHugeTrees: p.popJungleHugeTrees = iv; break;
    case TuningField::PopJungleVines: p.popJungleVines = iv; break;
    case TuningField::PopDirtVeins: p.popDirtVeins = iv; break;
    case TuningField::PopGravelVeins: p.popGravelVeins = iv; break;
    case TuningField::PopSnowPass: p.popSnowPass = iv; break;
    case TuningField::FlowerAttempts: p.flowerAttempts = iv; break;
    case TuningField::TallGrassAttempts: p.tallGrassAttempts = iv; break;
    case TuningField::HeightmapAmplitude: p.heightmapAmplitude = iv; break;
    case TuningField::HeightmapBaseHeight: p.heightmapBaseHeight = iv; break;
    case TuningField::HeightmapSeaLevel: p.heightmapSeaLevel = iv; break;
    case TuningField::HeightmapFreezeTemp: p.heightmapFreezeTemp = static_cast<float>(v); break;
    case TuningField::NearPlane: p.nearPlane = static_cast<float>(v); break;
    case TuningField::DepthNearBoost: p.depthNearBoost = static_cast<float>(v); break;
    case TuningField::RendererAabbMargin: p.rendererAabbMargin = static_cast<float>(v); break;
    case TuningField::CursorSize: p.cursorSize = iv; break;
    case TuningField::TexturePartialUpload: p.texturePartialUpload = iv; break;
    }
}

// Fixed row under the preset selector: the FPS cap must never scroll away.
const KnobDef kTargetFpsDef = {TuningField::TargetFps, "Target FPS", 0, 60, 15, "", false};
constexpr int_t BUTTON_TARGET_FPS = 706;

const KnobDef kFrameKnobs[] = {
    {TuningField::ChunkBuildBudgetMs, "Chunk Build Budget", 0, 16, 1, " ms", false},
    {TuningField::GenerationBudgetUs, "Generation Budget/Tick", 0, 16000, 500, " us", false},
    {TuningField::GenerationFrameBudgetUs, "Generation Budget/Frame", 0, 16000, 500, " us", false},
    {TuningField::PopulateBudgetUs, "Populate Budget", 0, 16000, 500, " us", false},
    {TuningField::LightingBudgetUs, "Lighting Budget", 0, 16000, 500, " us", false},
    {TuningField::LightingInteractiveBudgetUs, "Lighting Burst Budget", 0, 16000, 500, " us", false},
    {TuningField::LightingUpdatesPerFrame, "Lighting Updates/Frame", 16, 1024, 32, "", false},
    {TuningField::StreamingFrameBudgetUs, "Streaming Frame Budget", 0, 24000, 1000, " us", false},
    {TuningField::GenerationStepsPerTick, "Generation Steps/Tick", 1, 64, 1, "", false},
    {TuningField::GenerationStepsPerFrame, "Generation Steps/Frame", 0, 32, 1, "", false},
    {TuningField::GenerationSourceColumns, "Gen Source Columns/Step", 1, 289, 8, "", false},
    {TuningField::StructureSourceColumns, "Struct Source Columns/Step", 1, 289, 16, "", false},
    {TuningField::PopulateStepsPerTick, "Populate Steps/Tick", 1, 32, 1, "", false},
    {TuningField::PopulateChunksPerTick, "Populate Chunks/Tick", 0, 4, 1, "", false},
};

const KnobDef kMeshKnobs[] = {
    {TuningField::ChunkBuildBlocksPerStep, "Chunk Build Blocks/Step", 64, 4096, 64, "", false},
    {TuningField::ChunkBuildStepUs, "Chunk Build Step Budget", 0, 16000, 500, " us", false},
    {TuningField::MaxRendererUpdatesPerFrame, "Renderer Updates/Frame", 1, 40, 1, "", false},
    {TuningField::RendererUpdateCandidates, "Renderer Update Candidates", 1, 128, 4, "", false},
    {TuningField::UrgentMeshBudgetMs, "Urgent Mesh Budget", 0, 40, 1, " ms", false},
    {TuningField::MeshRamTargetMiB, "Mesh RAM Target", 2, 8, 1, " MiB", false},
    {TuningField::MeshRamHardMiB, "Mesh RAM Hard Cap", 4, 10, 1, " MiB", false},
    {TuningField::MeshRamEmergencyFreeKb, "Mesh Emergency Free RAM", 512, 8192, 256, " KiB", false},
    {TuningField::MeshTrimSoftPerFrame, "Mesh Trim Soft/Frame", 0, 16, 1, "", false},
    {TuningField::MeshTrimHardPerFrame, "Mesh Trim Hard/Frame", 0, 32, 1, "", false},
    {TuningField::GreedyMeshEnabled, "Greedy Mesh", 0, 1, 1, "", false},
    {TuningField::GreedyMaxMerge, "Greedy Max Merge", 1, 16, 1, "", false},
    {TuningField::GreedySlicesPerStep, "Greedy Slices/Step", 1, 16, 1, "", false},
    {TuningField::FaceCullEyeMargin, "Face Cull Eye Margin", 0, 16, 0.5f, " blk", true},
    {TuningField::UnderwaterCullDistance, "Underwater Cull Distance", 8, 64, 1, " blk", true},
    {TuningField::MaxChunkUnloadsPerTick, "Chunk Unloads/Tick", 1, 8, 1, "", false},
    {TuningField::MinUnusedTicksBeforeUnload, "Unused Ticks Before Unload", 0, 600, 10, "", false},
    {TuningField::MpChunkPromotionsPerTick, "MP Chunk Promotions/Tick", 1, 8, 1, "", false},
};

const KnobDef kWorldGenKnobs[] = {
    {TuningField::FastWorldgen, "Fast World Generation", 0, 1, 1, "", false},
    {TuningField::CaveSourceRadius, "Cave Source Radius", 0, 8, 1, " chunks", false},
    {TuningField::PopWaterSprings, "Water Springs/Chunk", 0, 50, 1, "", false},
    {TuningField::PopLavaSprings, "Lava Springs/Chunk", 0, 20, 1, "", false},
    {TuningField::PopDungeons, "Dungeons/Chunk", 0, 8, 1, "", false},
    {TuningField::PopLakes, "Lakes", 0, 1, 1, "", false},
    {TuningField::PopTreesMax, "Trees/Chunk Max", -1, 50, 1, "", false},
    {TuningField::PopGrassMax, "Grass Calls/Chunk Max", -1, 50, 1, "", false},
    {TuningField::PopJungleHugeTrees, "Jungle Huge Trees", 0, 1, 1, "", false},
    {TuningField::PopJungleVines, "Jungle Vines/Chunk", 0, 50, 1, "", false},
    {TuningField::PopDirtVeins, "Dirt Veins/Chunk", 0, 40, 1, "", false},
    {TuningField::PopGravelVeins, "Gravel Veins/Chunk", 0, 40, 1, "", false},
    {TuningField::PopSnowPass, "Snow Pass", 0, 1, 1, "", false},
    {TuningField::FlowerAttempts, "Flower Attempts", 0, 128, 4, "", false},
    {TuningField::TallGrassAttempts, "Tall Grass Attempts", 0, 256, 4, "", false},
    {TuningField::HeightmapAmplitude, "Heightmap Amplitude", 0, 64, 1, " blk", false},
    {TuningField::HeightmapBaseHeight, "Heightmap Base Height", 32, 96, 1, " blk", false},
    {TuningField::HeightmapSeaLevel, "Heightmap Sea Level", 32, 96, 1, " blk", false},
    {TuningField::HeightmapFreezeTemp, "Heightmap Freeze Temp", -1, 1.5f, 0.05f, "", true},
};

const KnobDef kEntityKnobs[] = {
    {TuningField::MaxParticlesPerLayer, "Particles/Layer Max", 0, 1024, 16, "", false},
    {TuningField::RandomDisplayProbes, "Random Display Probes/Tick", 0, 1000, 16, "", false},
    {TuningField::DynamicTextureIntervalTicks, "Animated Texture Interval", 0, 32, 1, " ticks", false},
    {TuningField::EntityRenderRadius, "Entity Render Radius", 8, 64, 1, " blk", true},
    {TuningField::PlayerRenderRadius, "Player Render Radius", 16, 96, 2, " blk", true},
    {TuningField::MaxLiveMobs, "Live Mobs Max", 0, 32, 1, "", false},
    {TuningField::MobSpawnIntervalTicks, "Mob Spawn Interval", 1, 32, 1, " ticks", false},
    {TuningField::MobSpawnYBand, "Mob Spawn Y Band", 0, 64, 1, " blk", false},
    {TuningField::PathfindBudgetPerTick, "Pathfind Budget/Tick", 0, 8, 1, "", false},
    {TuningField::PathfindMaxNodes, "Pathfind Max Nodes", 16, 1024, 16, "", false},
    {TuningField::WorldgenAnimalGroupMax, "Worldgen Animal Group Max", 0, 8, 1, "", false},
    {TuningField::WorldgenAnimalLiveMax, "Worldgen Animal Live Max", 0, 64, 2, "", false},
    {TuningField::EntityAiNearRadius, "Entity AI Near Radius", 4, 48, 1, " blk", true},
    {TuningField::EntityAiFarRadius, "Entity AI Far Radius", 16, 96, 2, " blk", true},
    {TuningField::EntityAiMidDivisor, "Entity AI Mid Tick Divisor", 1, 8, 1, "", false},
    {TuningField::EntityAiFarDivisor, "Entity AI Far Tick Divisor", 1, 8, 1, "", false},
    {TuningField::RandomBlockTicksPerChunk, "Random Block Ticks/Chunk", 0, 32, 1, "", false},
    {TuningField::RandomTickChunksPerTick, "Random Tick Chunks/Tick", 0, 25, 1, "", false},
};

const KnobDef kPresentationKnobs[] = {
    {TuningField::NearPlane, "Near Plane", 0.05f, 0.30f, 0.01f, "", true},
    {TuningField::DepthNearBoost, "Depth Near Boost", 1, 5, 0.25f, "x", true},
    {TuningField::RendererAabbMargin, "Renderer AABB Margin", 0, 8, 0.5f, " blk", true},
    {TuningField::CursorSize, "Software Cursor Size", 8, 32, 1, "", false},
    {TuningField::TexturePartialUpload, "Partial Texture Upload", 0, 1, 1, "", false},
};

struct CategoryDef
{
    const char *name;
    const char *shortName;
    const char *applyNote;
    const char *rebuildNote;
    const KnobDef *knobs;
    int_t knobCount;
};

const CategoryDef kCategories[] = {
    {"Frame & Pacing", "Frame", "Live — budgets apply immediately", nullptr,
        kFrameKnobs, static_cast<int_t>(sizeof(kFrameKnobs) / sizeof(kFrameKnobs[0]))},
    {"Mesh & Memory", "Mesh", "Live — mesh/memory budgets apply immediately", nullptr,
        kMeshKnobs, static_cast<int_t>(sizeof(kMeshKnobs) / sizeof(kMeshKnobs[0]))},
    {"World Generation", "World", "New chunks only — saved chunks and level.dat are never rewritten",
        "Rebuild only: full 3D generator and vanilla biome field are compile-time in this build",
        kWorldGenKnobs, static_cast<int_t>(sizeof(kWorldGenKnobs) / sizeof(kWorldGenKnobs[0]))},
    {"Entities & Particles", "Ent.", "Live — caps and radii apply immediately", nullptr,
        kEntityKnobs, static_cast<int_t>(sizeof(kEntityKnobs) / sizeof(kEntityKnobs[0]))},
    {"Presentation", "Disp.", "Live — projection/depth apply next frame",
        "Rebuild only: resolution, sine table, linear depth, lagometer, buffer sizes",
        kPresentationKnobs, static_cast<int_t>(sizeof(kPresentationKnobs) / sizeof(kPresentationKnobs[0]))},
};
constexpr int_t CATEGORY_COUNT = static_cast<int_t>(sizeof(kCategories) / sizeof(kCategories[0]));
constexpr int_t WORLDGEN_CATEGORY = 2;

bool categoryIsWorldgenField(const KnobDef &def)
{
    switch (def.field)
    {
    case TuningField::FastWorldgen:
    case TuningField::CaveSourceRadius:
    case TuningField::PopWaterSprings:
    case TuningField::PopLavaSprings:
    case TuningField::PopDungeons:
    case TuningField::PopLakes:
    case TuningField::PopTreesMax:
    case TuningField::PopGrassMax:
    case TuningField::PopJungleHugeTrees:
    case TuningField::PopJungleVines:
    case TuningField::PopDirtVeins:
    case TuningField::PopGravelVeins:
    case TuningField::PopSnowPass:
    case TuningField::FlowerAttempts:
    case TuningField::TallGrassAttempts:
    case TuningField::HeightmapAmplitude:
    case TuningField::HeightmapBaseHeight:
    case TuningField::HeightmapSeaLevel:
    case TuningField::HeightmapFreezeTemp:
        return true;
    default:
        return false;
    }
}

std::string formatKnobValue(const KnobDef &def, double value)
{
    char buf[96];
    if (def.field == TuningField::TargetFps)
    {
        if (value <= 0.5)
            return std::string(def.label) + ": Uncapped";
        std::snprintf(buf, sizeof(buf), "%s: %d%s", def.label, static_cast<int>(std::llround(value)), def.unit);
        return buf;
    }
    if (def.maxValue <= 1.0f && def.minValue >= 0.0f && !def.isFloat)
        return std::string(def.label) + (value > 0.5 ? ": ON" : ": OFF");
    if (def.isFloat)
        std::snprintf(buf, sizeof(buf), "%s: %.2g%s", def.label, value, def.unit);
    else
        std::snprintf(buf, sizeof(buf), "%s: %lld%s", def.label, static_cast<long long>(std::llround(value)), def.unit);
    return buf;
}
} // namespace

class Ps2TuningKnobSlider : public LegacyOptionSlider
{
public:
    Ps2TuningKnobSlider(int_t id, int_t x, int_t y, int_t w, int_t h,
        GameSettings *settingsValue, const KnobDef *defValue, GuiPs2TuningSettings *ownerValue)
        : LegacyOptionSlider(id, x, y, w, h, settingsValue, EnumOptions::FOV),
          def(defValue), owner(ownerValue)
    {
    }

protected:
    float_t readValue() const override
    {
        const double v = tuningFieldValue(Ps2TuningRuntime::profile(), def->field);
        if (def->field == TuningField::TargetFps)
        {
            // Discrete stops only: continuous interpolation let sanitize()
            // snap 45 back to 30, so right-arrow from the 30 default looked
            // dead. Position is the stop index, not the raw value.
            static const int kFpsStops[] = {15, 20, 35, 60, 0}; // 0 = Uncapped, last stop after 60
            int index = 0;
            for (int i = 0; i < 5; ++i)
            {
                if (std::llround(v) == kFpsStops[i])
                    index = i;
            }
            return static_cast<float_t>(index) / 4.0f;
        }
        const double range = static_cast<double>(def->maxValue) - static_cast<double>(def->minValue);
        if (range <= 0.0)
            return 0.0f;
        double n = (v - def->minValue) / range;
        return static_cast<float_t>(n < 0.0 ? 0.0 : (n > 1.0 ? 1.0 : n));
    }

    void writeValue(float_t value) override
    {
        double v;
        if (def->field == TuningField::TargetFps)
        {
            static const int kFpsStops[] = {15, 20, 35, 60, 0}; // 0 = Uncapped, last stop after 60
            int index = static_cast<int>(std::round(static_cast<double>(value) * 4.0));
            index = index < 0 ? 0 : (index > 4 ? 4 : index);
            v = kFpsStops[index];
        }
        else
        {
            const double range = static_cast<double>(def->maxValue) - static_cast<double>(def->minValue);
            v = def->minValue + static_cast<double>(value) * range;
            if (def->step > 0.0f)
            {
                const double steps = std::round((v - def->minValue) / def->step);
                v = def->minValue + steps * def->step;
            }
        }
        Ps2TuningProfile p = Ps2TuningRuntime::profile();
        if (def->field == TuningField::FastWorldgen)
        {
            // Master toggle: sets the whole derived bundle at once.
            Ps2TuningProfilePolicy::applyFastWorldgenBundle(p, v > 0.5);
        }
        else
        {
            setTuningFieldValue(p, def->field, v);
        }
        Ps2TuningProfilePolicy::sanitize(p);
        Ps2TuningRuntime::setProfile(p);
        if (owner != nullptr)
            owner->markDirty();
        if (def->field == TuningField::FastWorldgen && owner != nullptr)
            owner->pendingRebuild = true;
    }

    std::string buildLabel() const override
    {
        std::string label = formatKnobValue(*def, tuningFieldValue(Ps2TuningRuntime::profile(), def->field));
        // Long labels used to spill past both panel edges (the slider draws
        // centered). Trim to the actual row width, measured with the font.
        Minecraft *mcNow = Minecraft::getMinecraft();
        if (mcNow != nullptr && mcNow->fontRenderer != nullptr)
            label = mcNow->fontRenderer->trimStringToWidth(label, std::max(1, width - 12));
        return label;
    }

    float_t keyboardStep() const override
    {
        const float range = def->maxValue - def->minValue;
        if (range <= 0.0f)
            return 1.0f;
        const float step = def->field == TuningField::TargetFps ? 15.0f : def->step;
        return step / range;
    }

private:
    const KnobDef *def;
    GuiPs2TuningSettings *owner;
};

class Ps2TuningPresetSlider : public LegacyOptionSlider
{
public:
    Ps2TuningPresetSlider(int_t id, int_t x, int_t y, int_t w, int_t h,
        GameSettings *settingsValue, GuiPs2TuningSettings *ownerValue)
        : LegacyOptionSlider(id, x, y, w, h, settingsValue, EnumOptions::FOV),
          owner(ownerValue)
    {
    }

protected:
    float_t readValue() const override
    {
        // The slider owns its position (screen presetIndex). Deriving it from
        // the profile every frame was the "stuck at base" bug: Performance's
        // profile part equals Default's, so the knob kept parking at stop 0
        // and right-arrow re-applied stop 1 forever.
        const int index = owner != nullptr ? owner->presetIndex : 1;
        return static_cast<float_t>(index) / 5.0f;
    }

    void writeValue(float_t value) override
    {
        int index = static_cast<int>(std::round(static_cast<double>(value) * 5.0));
        index = index < 0 ? 0 : (index > 5 ? 5 : index);
        if (owner != nullptr)
            owner->applyPreset(index);
    }

    std::string buildLabel() const override
    {
        int matching = Ps2TuningProfilePolicy::matchingPreset(Ps2TuningRuntime::profile());
        // Performance's profile part equals Default on a fast-worldgen build;
        // the settings side (Performance Mode) is what distinguishes it.
        if (matching == static_cast<int>(Ps2TuningProfilePolicy::Ps2TuningPreset::Default) &&
            settings != nullptr && settings->performanceMode)
            matching = static_cast<int>(Ps2TuningProfilePolicy::Ps2TuningPreset::Performance);
        std::string label;
        if (matching < 0 || (owner != nullptr && matching != owner->presetIndex))
            label = "Preset: Custom";
        else
            label = std::string("Preset: ") +
                Ps2TuningProfilePolicy::presetName(static_cast<Ps2TuningProfilePolicy::Ps2TuningPreset>(matching));
        Minecraft *mcNow = Minecraft::getMinecraft();
        if (mcNow != nullptr && mcNow->fontRenderer != nullptr)
            label = mcNow->fontRenderer->trimStringToWidth(label, std::max(1, width - 12));
        return label;
    }

    float_t keyboardStep() const override { return 0.2f; }

private:
    GuiPs2TuningSettings *owner;
};

GuiPs2TuningSettings::GuiPs2TuningSettings(GuiScreen *parent, GameSettings *settingsValue,
    LegacyOptionsBackgroundMode backgroundModeValue)
    : LegacyOptionsScreen(parent, settingsValue, backgroundModeValue),
      categoryIndex(0), presetIndex(1), scrollOffset(0), dirty(false), pendingRebuild(false),
      entryLatch(true),
      lastSaveUs(0)
{
    for (int i = 0; i < 4; ++i)
    {
        repeatStartUs[i] = 0;
        repeatLastUs[i] = 0;
    }
}

void GuiPs2TuningSettings::markDirty()
{
    dirty = true;
}

void GuiPs2TuningSettings::setStatus(const std::string &text)
{
    statusText = text;
}

int_t GuiPs2TuningSettings::derivePresetIndex() const
{
    int matching = Ps2TuningProfilePolicy::matchingPreset(Ps2TuningRuntime::profile());
    if (matching == static_cast<int>(Ps2TuningProfilePolicy::Ps2TuningPreset::Default) &&
        settings != nullptr && settings->performanceMode)
        matching = static_cast<int>(Ps2TuningProfilePolicy::Ps2TuningPreset::Performance);
    return matching;
}

void GuiPs2TuningSettings::initGui()
{
    // Rows: Restore, Preset, Target FPS, VISIBLE_KNOB_ROWS knobs, status
    // (drawn only), Done. Tabs are drawn above the panel. Nine rows total:
    // that is what fits the Compact panel at 640x448 without overflowing
    // into the hint row (hardware screenshot showed row 10 spilling out).
    entryLatch = true;
    configureLegacyLayout(3 + VISIBLE_KNOB_ROWS + 2, true, LegacyOptionsLayoutPreset::Compact);
    const int_t derived = derivePresetIndex();
    if (derived >= 0)
        presetIndex = derived;
    rebuildCategory();
}

void GuiPs2TuningSettings::rebuildCategory()
{
    for (GuiButton *b : controlList)
        delete b;
    controlList.clear();
    scrollOffset = 0;
    // Re-derive the parked preset only from an exact match; a Custom profile
    // keeps the slider where the user left it (the "stuck at base" fix).
    const int_t derived = derivePresetIndex();
    if (derived >= 0)
        presetIndex = derived;

    const int_t x = legacyLayout.contentX;
    const int_t w = legacyLayout.contentWidth;
    const int_t h = legacyLayout.rowHeight;

    controlList.push_back(new LegacyGuiButton(BUTTON_RESTORE_DEFAULTS, x, legacyLayout.rowY(0), w, h,
        uiText("Restore Defaults")));
    controlList.push_back(new Ps2TuningPresetSlider(BUTTON_PRESET, x, legacyLayout.rowY(1), w, h,
        settings, this));
    controlList.push_back(new Ps2TuningKnobSlider(BUTTON_TARGET_FPS, x, legacyLayout.rowY(2), w, h,
        settings, &kTargetFpsDef, this));

    const CategoryDef &cat = kCategories[categoryIndex];
    const bool worldLoaded = mc != nullptr && mc->theWorld != nullptr;
    const bool lockWorldgen = categoryIndex == WORLDGEN_CATEGORY && worldLoaded;
    for (int_t i = 0; i < cat.knobCount; ++i)
    {
        LegacyOptionSlider *slider = new Ps2TuningKnobSlider(KNOB_ID_BASE + i, x,
            legacyLayout.rowY(3), w, h, settings, &cat.knobs[i], this);
        if (lockWorldgen && categoryIsWorldgenField(cat.knobs[i]))
            slider->enabled = false;
        controlList.push_back(slider);
    }

    controlList.push_back(new LegacyGuiButton(BUTTON_DONE,
        x, legacyLayout.rowY(3 + VISIBLE_KNOB_ROWS + 1), w, h, uiText("Done")));

    selectedControlIndex = FIRST_KNOB_CONTROL;
    positionKnobRows();
    pendingRebuild = false;
}

void GuiPs2TuningSettings::positionKnobRows()
{
    const CategoryDef &cat = kCategories[categoryIndex];
    for (int_t i = 0; i < cat.knobCount; ++i)
    {
        const int_t controlIndex = FIRST_KNOB_CONTROL + i;
        if (controlIndex >= static_cast<int_t>(controlList.size()))
            break;
        GuiButton *button = controlList[controlIndex];
        if (button == nullptr)
            continue;
        const int_t visibleIndex = i - scrollOffset;
        if (visibleIndex >= 0 && visibleIndex < VISIBLE_KNOB_ROWS)
            button->yPosition = legacyLayout.rowY(3 + visibleIndex);
        else
            button->yPosition = height + 100; // parked below the screen
    }
}

void GuiPs2TuningSettings::ensureSelectedVisible()
{
    const CategoryDef &cat = kCategories[categoryIndex];
    const int_t knobIndex = selectedControlIndex - FIRST_KNOB_CONTROL;
    if (knobIndex < 0 || knobIndex >= cat.knobCount)
    {
        positionKnobRows();
        return;
    }
    const int_t maxScroll = std::max(0, static_cast<int_t>(cat.knobCount) - VISIBLE_KNOB_ROWS);
    if (knobIndex < scrollOffset)
        scrollOffset = knobIndex;
    else if (knobIndex >= scrollOffset + VISIBLE_KNOB_ROWS)
        scrollOffset = knobIndex - VISIBLE_KNOB_ROWS + 1;
    scrollOffset = std::max(0, std::min(scrollOffset, maxScroll));
    positionKnobRows();
}

void GuiPs2TuningSettings::switchCategory(int_t direction)
{
    const int_t next = (categoryIndex + direction + CATEGORY_COUNT) % CATEGORY_COUNT;
    if (next == categoryIndex)
        return;
    categoryIndex = next;
    statusText.clear();
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    rebuildCategory();
}

void GuiPs2TuningSettings::updateScreen()
{
    // Single pad poll per frame. platformTextInputSnapshot() is an edge
    // detector: calling LegacyOptionsScreen::updateScreen() first consumed
    // the pressed edges, so this screen's own second poll never saw L1/R1
    // (tabs looked dead) — the PS2 branch of the base screen is therefore
    // replicated here instead of delegated. GuiScreen::updateScreen() still
    // runs (timers/sound), and selection sync is the base's own helper.
    GuiScreen::updateScreen();
    syncLegacySelection();

    if (pendingRebuild)
    {
        rebuildCategory();
        return;
    }

    if (platformTextInputExclusive())
        return;

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

    std::uint32_t pressed = pad.pressed;
    if (entryLatch)
    {
        // The Cross press that opened this screen must not also activate
        // whatever is focused here (same guard as LegacyOptionsScreen).
        pressed &= ~PLATFORM_TEXT_TYPE;
        if ((pad.held & PLATFORM_TEXT_TYPE) == 0)
            entryLatch = false;
    }

    if ((pressed & PLATFORM_TEXT_PREV_PAGE) != 0)
    {
        switchCategory(-1);
        return;
    }
    if ((pressed & PLATFORM_TEXT_NEXT_PAGE) != 0)
    {
        switchCategory(1);
        return;
    }

    if ((pressed & (PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT)) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        returnToParent();
        return;
    }
    if ((pressed & PLATFORM_TEXT_UP) != 0)
        moveLegacySelection(-1);
    else if ((pressed & PLATFORM_TEXT_DOWN) != 0)
        moveLegacySelection(1);
    if ((pressed & PLATFORM_TEXT_LEFT) != 0)
        adjustLegacySelection(-1);
    else if ((pressed & PLATFORM_TEXT_RIGHT) != 0)
        adjustLegacySelection(1);
    if ((pressed & PLATFORM_TEXT_TYPE) != 0)
        activateLegacySelection();

    // Hold-to-repeat: the base screen reacts to pressed edges only.
    const long long nowUs = static_cast<long long>(PlatformCompat::getMonotonicMicros());
    const std::uint32_t held = pad.held;
    const std::uint32_t dirs[4] = {PLATFORM_TEXT_LEFT, PLATFORM_TEXT_RIGHT, PLATFORM_TEXT_UP, PLATFORM_TEXT_DOWN};
    for (int i = 0; i < 4; ++i)
    {
        if ((held & dirs[i]) == 0)
        {
            repeatStartUs[i] = 0;
            repeatLastUs[i] = 0;
            continue;
        }
        if (repeatStartUs[i] == 0)
        {
            repeatStartUs[i] = nowUs;
            repeatLastUs[i] = nowUs;
            continue;
        }
        if (nowUs - repeatStartUs[i] >= REPEAT_DELAY_US && nowUs - repeatLastUs[i] >= REPEAT_INTERVAL_US)
        {
            repeatLastUs[i] = nowUs;
            if (i == 0)
                adjustLegacySelection(-1);
            else if (i == 1)
                adjustLegacySelection(1);
            else if (i == 2)
                moveLegacySelection(-1);
            else
                moveLegacySelection(1);
            if (pendingRebuild)
                break;
        }
    }

    ensureSelectedVisible();

    if (dirty && (lastSaveUs == 0 || nowUs - lastSaveUs >= SAVE_THROTTLE_US))
    {
        if (settings != nullptr)
            settings->saveOptions();
        dirty = false;
        lastSaveUs = nowUs;
    }
}

void GuiPs2TuningSettings::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled || settings == nullptr)
        return;

    if (button->id == BUTTON_RESTORE_DEFAULTS)
    {
        Ps2TuningRuntime::resetToDefaults();
        settings->saveOptions();
        dirty = false;
        setStatus("Defaults restored (tuning only; other settings untouched)");
        pendingRebuild = true;
        return;
    }
    if (button->id == BUTTON_DONE)
    {
        returnToParent();
        return;
    }
}

void GuiPs2TuningSettings::returnToParent()
{
    if (dirty && settings != nullptr)
        settings->saveOptions();
    dirty = false;
    LegacyOptionsScreen::returnToParent();
}

void GuiPs2TuningSettings::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawLegacyBackground(partialTick);
    const CategoryDef &cat = kCategories[categoryIndex];

    // Tab strip above the panel: L1/R1 switch categories; the active tab is
    // filled and underlined, the rest are dimmed with separators. Names are
    // trimmed to their slot so neighbouring tabs can never run together.
    {
        const int_t tabH = legacyLayout.rowHeight;
        const int_t tabY = legacyLayout.panelY - tabH - 2;
        const int_t tabW = legacyLayout.contentWidth / CATEGORY_COUNT;
        for (int_t i = 0; i < CATEGORY_COUNT; ++i)
        {
            const int_t tabX = legacyLayout.contentX + i * tabW;
            const int_t tabRight = (i + 1 == CATEGORY_COUNT)
                ? legacyLayout.contentX + legacyLayout.contentWidth
                : tabX + tabW - 1;
            const bool active = i == categoryIndex;
            if (active)
                drawRect(tabX, tabY, tabRight, tabY + tabH - 1, static_cast<int_t>(0x70406090u));
            if (i > 0)
                drawRect(tabX - 1, tabY + 2, tabX - 1, tabY + tabH - 3, static_cast<int_t>(0x80ffffffu));
            const std::string label = fontRenderer != nullptr
                ? fontRenderer->trimStringToWidth(kCategories[i].shortName, std::max(1, tabW - 4))
                : kCategories[i].shortName;
            drawCenteredString(fontRenderer, label, tabX + tabW / 2,
                legacyOptionTextY(tabY, tabH), active ? 0xffffff : 0xa0a0a0);
        }
    }

    // Status row inside the panel (drawn only): transient status wins, then
    // the category apply-note, the scroll counter, and the rebuild note if
    // it still fits. Everything is trimmed to the panel width — nothing is
    // ever drawn over the hint row below the panel.
    {
        const bool worldLoaded = mc != nullptr && mc->theWorld != nullptr;
        std::string line = statusText;
        if (line.empty())
        {
            line = (categoryIndex == WORLDGEN_CATEGORY && worldLoaded)
                ? "Locked: world loaded (mixed terrain)"
                : cat.applyNote;
        }
        if (cat.knobCount > VISIBLE_KNOB_ROWS)
        {
            char scrollBuf[32];
            std::snprintf(scrollBuf, sizeof(scrollBuf), "%d-%d/%d", static_cast<int>(scrollOffset) + 1,
                static_cast<int>(std::min(scrollOffset + VISIBLE_KNOB_ROWS, cat.knobCount)),
                static_cast<int>(cat.knobCount));
            line += "  ";
            line += scrollBuf;
        }
        if (cat.rebuildNote != nullptr)
            line += std::string("  |  ") + cat.rebuildNote;
        if (fontRenderer != nullptr)
            line = fontRenderer->trimStringToWidth(line, std::max(1, legacyLayout.contentWidth - 4));
        const int_t statusY = legacyLayout.rowY(3 + VISIBLE_KNOB_ROWS);
        drawCenteredString(fontRenderer, line, width / 2,
            legacyOptionTextY(statusY, legacyLayout.rowHeight), 0xd8d8d8);
    }

    updateLegacyPointerHover(mouseX, mouseY);
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

// Preset application lives here (not in the slider) because the Performance
// side must go through the exact existing Performance Mode code path.
void GuiPs2TuningSettings::applyPreset(int_t index)
{
    using Preset = Ps2TuningProfilePolicy::Ps2TuningPreset;
    const Preset preset = static_cast<Preset>(index); // slider-stop order == enum order
    presetIndex = index;

    Ps2TuningProfile presetProfile;
    Ps2TuningProfilePolicy::applyPreset(presetProfile, preset);

    const bool worldLoaded = mc != nullptr && mc->theWorld != nullptr;
    if (worldLoaded)
    {
        // Generation fields are locked in a loaded world: apply everything
        // else from the preset and say so visibly (never silently mixed).
        // Start from the preset profile, restore the current worldgen fields.
        const Ps2TuningProfile before = Ps2TuningRuntime::profile();
        Ps2TuningProfile restored = presetProfile;
        restored.fastWorldgen = before.fastWorldgen;
        restored.caveSourceRadius = before.caveSourceRadius;
        restored.popWaterSprings = before.popWaterSprings;
        restored.popLavaSprings = before.popLavaSprings;
        restored.popDungeons = before.popDungeons;
        restored.popLakes = before.popLakes;
        restored.popTreesMax = before.popTreesMax;
        restored.popGrassMax = before.popGrassMax;
        restored.popJungleHugeTrees = before.popJungleHugeTrees;
        restored.popJungleVines = before.popJungleVines;
        restored.popDirtVeins = before.popDirtVeins;
        restored.popGravelVeins = before.popGravelVeins;
        restored.popSnowPass = before.popSnowPass;
        restored.flowerAttempts = before.flowerAttempts;
        restored.tallGrassAttempts = before.tallGrassAttempts;
        restored.heightmapAmplitude = before.heightmapAmplitude;
        restored.heightmapBaseHeight = before.heightmapBaseHeight;
        restored.heightmapSeaLevel = before.heightmapSeaLevel;
        restored.heightmapFreezeTemp = before.heightmapFreezeTemp;
        Ps2TuningProfilePolicy::sanitize(restored);
        Ps2TuningRuntime::setProfile(restored);
    }
    else
    {
        Ps2TuningRuntime::setProfile(presetProfile);
    }

    if (preset == Preset::Performance || preset == Preset::PerformancePlus ||
        preset == Preset::PerformanceExtreme || preset == Preset::PerformanceLimit)
    {
        // Performance Mode is preset-owned state now (no standalone toggle):
        // pin the view rung through the same setOptionFloatValue path the
        // old toggle used. Performance through Extreme pin rung 2; Limit
        // also asks for rung 1 (16 blocks), the smallest rung the ladder
        // allows. Target FPS = Uncapped already lives in the profile.
        settings->performanceMode = true;
        settings->unlockFps = false; // retired; superseded by the Uncapped stop
        settings->saveOptions();
        const float performanceFraction = preset == Preset::PerformanceLimit
            ? 0.0f
            : static_cast<float>(PS2_PERFORMANCE_VIEW_RADIUS - PS2_VIEW_DISTANCE_MIN_RADIUS) /
                  static_cast<float>(PS2_VIEW_DISTANCE_MAX_RADIUS - PS2_VIEW_DISTANCE_MIN_RADIUS);
        settings->setOptionFloatValue(EnumOptions::RENDER_DISTANCE_FINE, performanceFraction);
        const char *tier = Ps2TuningProfilePolicy::presetName(preset);
        setStatus(worldLoaded
            ? std::string(tier) + " preset applied (generation part skipped: world loaded)"
            : std::string(tier) + " preset: Performance Mode ON, FPS uncapped" +
                  (preset == Preset::PerformanceLimit ? ", view rung 1, textures static" : ""));
    }
    else
    {
        // Default / Quality turn Performance Mode back off (same semantics
        // as the retired toggle's off path) so a preset never leaves the
        // rung pin stuck on with no way to clear it.
        if (settings->performanceMode || settings->unlockFps)
        {
            settings->performanceMode = false;
            settings->unlockFps = false;
            settings->saveOptions();
            settings->setOptionFloatValue(EnumOptions::RENDER_DISTANCE_FINE, 1.0f);
        }
        if (preset == Preset::Quality)
        {
            setStatus(worldLoaded
                ? "Quality preset applied except generation (world loaded: locked)"
                : "Quality preset: vanilla generation counts for new chunks");
        }
        else
        {
            setStatus(worldLoaded
                ? "Default preset applied except generation (world loaded: locked)"
                : "Default preset applied");
        }
    }
    markDirty();
    pendingRebuild = true;
}

#endif // PLATFORM_PS2
