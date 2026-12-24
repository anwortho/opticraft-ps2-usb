#pragma once

// Runtime PS2 tuning profile: the single source of truth for every knob that
// is exposed in the PS2-only "Tuning" menu. Pure data + pure functions (no
// game includes), so it is host-testable exactly like Ps2FramePacingPolicy /
// Ps2MeshMemoryPolicy. See Ps2TuningInventory.md for the exhaustive
// classification of all 253 PS2_* macros; only class (a) live and class (b)
// new-chunks knobs live here. Class (c) structural/compile-time knobs stay
// macros and are declared as build-time rows in the menu; class (d) dead
// knobs are not exposed at all.
//
// Defaults are initialized from the compiled macros, byte for byte: a fresh
// profile is the profile every current build ships. Changing a macro and
// recompiling changes the default; options.txt values then override it.
//
// Invariants enforced by sanitize() (never trust persisted input):
//   - meshRamHardBytes >= meshRamTargetBytes + 256 KiB, hard <= 10 MiB
//   - meshTrimHard >= meshTrimSoft
//   - entityAiFarRadius > entityAiNearRadius
//   - heightmapSeaLevel <= heightmapBaseHeight + 8
//   - targetFps snapped to {15,20,35,60,Uncapped} (schedule pacing averages exact)
//   - caveSourceRadius within the vanilla sweep bound 0..8
// The view-distance invariants (performanceMode pins rung 2, multiplayer
// cap PS2_MP_MAX_VIEW_DISTANCE_RADIUS=3) stay owned by ViewDistancePolicy /
// GameSettingsPersistence and are NOT duplicated here. Performance Mode and
// the retired unlockFps toggle are preset-owned state (see applyPreset /
// the menu), not profile fields of their own.

#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "ps2/tuning/Ps2CoreTuning.h"
#include "ps2/tuning/Ps2MeshTuning.h"
#include "ps2/tuning/Ps2PresentationTuning.h"
#include "ps2/tuning/Ps2WorldTuning.h"

struct Ps2TuningProfile
{
    // ---- Frame & pacing (live) ----
    int targetFps = PS2_TARGET_FPS;                    // 0 = uncapped
    int chunkBuildBudgetMs = PS2_CHUNK_BUILD_BUDGET_MS;
    int generationBudgetUs = PS2_GENERATION_BUDGET_US;
    int generationFrameBudgetUs = PS2_GENERATION_FRAME_BUDGET_US;
    int populateBudgetUs = PS2_POPULATE_BUDGET_US;
    int lightingBudgetUs = PS2_LIGHTING_BUDGET_US;
    int lightingInteractiveBudgetUs = PS2_LIGHTING_INTERACTIVE_BUDGET_US;
    int lightingUpdatesPerFrame = PS2_LIGHTING_UPDATES_PER_FRAME;
    int streamingFrameBudgetUs = PS2_STREAMING_FRAME_BUDGET_US; // 0 = independent ceilings
    int generationStepsPerTick = PS2_GENERATION_STEPS_PER_TICK;
    int generationStepsPerFrame = PS2_GENERATION_STEPS_PER_FRAME; // 0 = frame slice off
    int generationSourceColumns = PS2_GENERATION_SOURCE_COLUMNS_PER_STEP;
    int structureSourceColumns = PS2_STRUCTURE_SOURCE_COLUMNS_PER_STEP;
    int populateStepsPerTick = PS2_POPULATE_STEPS_PER_TICK;
    int populateChunksPerTick = PS2_POPULATE_CHUNKS_PER_TICK; // 0 = deferred decoration off

    // ---- Mesh & memory (live) ----
    int chunkBuildBlocksPerStep = PS2_CHUNK_BUILD_BLOCKS_PER_STEP;
    int chunkBuildStepUs = PS2_CHUNK_BUILD_STEP_US;
    int maxRendererUpdatesPerFrame = PS2_MAX_RENDERER_UPDATES_PER_FRAME;
    int rendererUpdateCandidates = PS2_RENDERER_UPDATE_CANDIDATES_PER_FRAME;
    int urgentMeshBudgetMs = PS2_URGENT_MESH_BUDGET_MS;
    std::uint32_t meshRamTargetBytes = PS2_MESH_RAM_TARGET_BYTES;
    std::uint32_t meshRamHardBytes = PS2_MESH_RAM_HARD_BYTES;
    std::uint32_t meshRamEmergencyFreeKb = PS2_MESH_RAM_EMERGENCY_FREE_KB;
    int meshTrimSoftPerFrame = PS2_MESH_TRIM_SOFT_MAX_PER_FRAME;
    int meshTrimHardPerFrame = PS2_MESH_TRIM_HARD_MAX_PER_FRAME;
    int greedyMeshEnabled = PS2_ENABLE_GREEDY_MESH;
    int greedyMaxMerge = PS2_GREEDY_MAX_MERGE;
    int greedySlicesPerStep = PS2_GREEDY_SLICES_PER_STEP;
    float faceCullEyeMargin = PS2_FACE_CULL_EYE_MARGIN;
    float underwaterCullDistance = PS2_UNDERWATER_TRANSLUCENT_CULL_DISTANCE;
    int maxChunkUnloadsPerTick = PS2_MAX_CHUNK_UNLOADS_PER_TICK;
    int minUnusedTicksBeforeUnload = PS2_MIN_UNUSED_TICKS_BEFORE_UNLOAD;
    int mpChunkPromotionsPerTick = PS2_MP_CHUNK_PROMOTIONS_PER_TICK;

    // ---- Entities, particles & simulation (live) ----
    int maxParticlesPerLayer = PS2_MAX_PARTICLES_PER_LAYER;
    int randomDisplayProbes = PS2_RANDOM_DISPLAY_PROBES;
    int dynamicTextureIntervalTicks = PS2_DYNAMIC_TEXTURE_INTERVAL_TICKS;
    float entityRenderRadius = PS2_ENTITY_RENDER_RADIUS_BLOCKS;
    float playerRenderRadius = PS2_PLAYER_RENDER_RADIUS_BLOCKS;
    int maxLiveMobs = PS2_MAX_LIVE_MOBS;
    int mobSpawnIntervalTicks = PS2_MOB_SPAWN_INTERVAL_TICKS;
    int mobSpawnYBand = PS2_MOB_SPAWN_Y_BAND; // 0 = vanilla full-column draw
    int pathfindBudgetPerTick = PS2_PATHFIND_BUDGET_PER_TICK;
    int pathfindMaxNodes = PS2_PATHFIND_MAX_NODES;
    int worldgenAnimalGroupMax = PS2_WORLDGEN_ANIMAL_GROUP_MAX; // 0 = vanilla
    int worldgenAnimalLiveMax = PS2_WORLDGEN_ANIMAL_LIVE_MAX;   // 0 = vanilla
    float entityAiNearRadius = PS2_ENTITY_AI_NEAR_RADIUS_BLOCKS;
    float entityAiFarRadius = PS2_ENTITY_AI_FAR_RADIUS_BLOCKS;
    int entityAiMidDivisor = PS2_ENTITY_AI_MID_TICK_DIVISOR;
    int entityAiFarDivisor = PS2_ENTITY_AI_FAR_TICK_DIVISOR;
    int randomBlockTicksPerChunk = PS2_RANDOM_BLOCK_TICKS_PER_CHUNK;
    int randomTickChunksPerTick = PS2_RANDOM_TICK_CHUNKS_PER_TICK; // 0 = visit all

    // ---- World generation (new chunks only; cave radius: next world entry) ----
    int fastWorldgen = PS2_FAST_WORLDGEN;
    int caveSourceRadius = PS2_CAVE_SOURCE_RADIUS;
    int popWaterSprings = PS2_POPULATE_WATER_SPRINGS;
    int popLavaSprings = PS2_POPULATE_LAVA_SPRINGS;
    int popDungeons = PS2_POPULATE_DUNGEONS;
    int popLakes = PS2_POPULATE_LAKES;
    int popTreesMax = PS2_POPULATE_TREES_PER_CHUNK_MAX;   // -1 = vanilla
    int popGrassMax = PS2_POPULATE_GRASS_PER_CHUNK_MAX;   // -1 = vanilla
    int popJungleHugeTrees = PS2_POPULATE_JUNGLE_HUGE_TREES;
    int popJungleVines = PS2_POPULATE_JUNGLE_VINES;
    int popDirtVeins = PS2_POPULATE_DIRT_VEINS;
    int popGravelVeins = PS2_POPULATE_GRAVEL_VEINS;
    int popSnowPass = PS2_POPULATE_SNOW_PASS;
    int flowerAttempts = PS2_FLOWER_PLACEMENT_ATTEMPTS;
    int tallGrassAttempts = PS2_TALL_GRASS_PLACEMENT_ATTEMPTS;
    int heightmapAmplitude = PS2_HEIGHTMAP_AMPLITUDE;
    int heightmapBaseHeight = PS2_HEIGHTMAP_BASE_HEIGHT;
    int heightmapSeaLevel = PS2_HEIGHTMAP_SEA_LEVEL;
    float heightmapFreezeTemp = PS2_HEIGHTMAP_FREEZE_TEMP;

    // ---- Presentation (live) ----
    float nearPlane = PS2_NEAR_PLANE;
    float depthNearBoost = PS2_DEPTH_NEAR_BOOST;
    float rendererAabbMargin = PS2_RENDERER_AABB_MARGIN;
    int cursorSize = PS2_CURSOR_SIZE;
    int texturePartialUpload = PS2_TEXTURE_PARTIAL_UPLOAD;

    bool operator==(const Ps2TuningProfile &o) const
    {
        return targetFps == o.targetFps && chunkBuildBudgetMs == o.chunkBuildBudgetMs &&
            generationBudgetUs == o.generationBudgetUs && generationFrameBudgetUs == o.generationFrameBudgetUs &&
            populateBudgetUs == o.populateBudgetUs && lightingBudgetUs == o.lightingBudgetUs &&
            lightingInteractiveBudgetUs == o.lightingInteractiveBudgetUs &&
            lightingUpdatesPerFrame == o.lightingUpdatesPerFrame &&
            streamingFrameBudgetUs == o.streamingFrameBudgetUs &&
            generationStepsPerTick == o.generationStepsPerTick &&
            generationStepsPerFrame == o.generationStepsPerFrame &&
            generationSourceColumns == o.generationSourceColumns &&
            structureSourceColumns == o.structureSourceColumns &&
            populateStepsPerTick == o.populateStepsPerTick &&
            populateChunksPerTick == o.populateChunksPerTick &&
            chunkBuildBlocksPerStep == o.chunkBuildBlocksPerStep && chunkBuildStepUs == o.chunkBuildStepUs &&
            maxRendererUpdatesPerFrame == o.maxRendererUpdatesPerFrame &&
            rendererUpdateCandidates == o.rendererUpdateCandidates && urgentMeshBudgetMs == o.urgentMeshBudgetMs &&
            meshRamTargetBytes == o.meshRamTargetBytes && meshRamHardBytes == o.meshRamHardBytes &&
            meshRamEmergencyFreeKb == o.meshRamEmergencyFreeKb && meshTrimSoftPerFrame == o.meshTrimSoftPerFrame &&
            meshTrimHardPerFrame == o.meshTrimHardPerFrame && greedyMeshEnabled == o.greedyMeshEnabled &&
            greedyMaxMerge == o.greedyMaxMerge && greedySlicesPerStep == o.greedySlicesPerStep &&
            faceCullEyeMargin == o.faceCullEyeMargin && underwaterCullDistance == o.underwaterCullDistance &&
            maxChunkUnloadsPerTick == o.maxChunkUnloadsPerTick &&
            minUnusedTicksBeforeUnload == o.minUnusedTicksBeforeUnload &&
            mpChunkPromotionsPerTick == o.mpChunkPromotionsPerTick &&
            maxParticlesPerLayer == o.maxParticlesPerLayer && randomDisplayProbes == o.randomDisplayProbes &&
            dynamicTextureIntervalTicks == o.dynamicTextureIntervalTicks &&
            entityRenderRadius == o.entityRenderRadius && playerRenderRadius == o.playerRenderRadius &&
            maxLiveMobs == o.maxLiveMobs && mobSpawnIntervalTicks == o.mobSpawnIntervalTicks &&
            mobSpawnYBand == o.mobSpawnYBand && pathfindBudgetPerTick == o.pathfindBudgetPerTick &&
            pathfindMaxNodes == o.pathfindMaxNodes && worldgenAnimalGroupMax == o.worldgenAnimalGroupMax &&
            worldgenAnimalLiveMax == o.worldgenAnimalLiveMax && entityAiNearRadius == o.entityAiNearRadius &&
            entityAiFarRadius == o.entityAiFarRadius && entityAiMidDivisor == o.entityAiMidDivisor &&
            entityAiFarDivisor == o.entityAiFarDivisor && randomBlockTicksPerChunk == o.randomBlockTicksPerChunk &&
            randomTickChunksPerTick == o.randomTickChunksPerTick && fastWorldgen == o.fastWorldgen &&
            caveSourceRadius == o.caveSourceRadius && popWaterSprings == o.popWaterSprings &&
            popLavaSprings == o.popLavaSprings && popDungeons == o.popDungeons && popLakes == o.popLakes &&
            popTreesMax == o.popTreesMax && popGrassMax == o.popGrassMax &&
            popJungleHugeTrees == o.popJungleHugeTrees && popJungleVines == o.popJungleVines &&
            popDirtVeins == o.popDirtVeins && popGravelVeins == o.popGravelVeins && popSnowPass == o.popSnowPass &&
            flowerAttempts == o.flowerAttempts && tallGrassAttempts == o.tallGrassAttempts &&
            heightmapAmplitude == o.heightmapAmplitude && heightmapBaseHeight == o.heightmapBaseHeight &&
            heightmapSeaLevel == o.heightmapSeaLevel && heightmapFreezeTemp == o.heightmapFreezeTemp &&
            nearPlane == o.nearPlane && depthNearBoost == o.depthNearBoost &&
            rendererAabbMargin == o.rendererAabbMargin && cursorSize == o.cursorSize &&
            texturePartialUpload == o.texturePartialUpload;
    }
    bool operator!=(const Ps2TuningProfile &o) const { return !(*this == o); }
};

inline Ps2TuningProfile ps2TuningCompiledDefaults()
{
    return Ps2TuningProfile{};
}

namespace Ps2TuningProfilePolicy
{
inline int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clampFloat(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline std::uint32_t clampU32(std::uint32_t v, std::uint32_t lo, std::uint32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int snapTargetFps(int fps)
{
    // Stop ladder: 15, 20, 35, 60, then Uncapped (0) LAST. 0 is a distinct
    // state ("present every field"), not the bottom of the scale: it only
    // ever means exactly what was stored, anything else snaps to the nearest
    // positive stop.
    if (fps == 0)
        return 0;
    static const int kStops[] = {15, 20, 35, 60};
    int best = kStops[0];
    int bestDist = fps < kStops[0] ? kStops[0] - fps : fps - kStops[0];
    for (int s : kStops)
    {
        const int d = fps < s ? s - fps : fps - s;
        if (d < bestDist)
        {
            bestDist = d;
            best = s;
        }
    }
    return best;
}

// Legacy compose kept for the options.txt migration path only: an old save
// with unlockFps=true maps to the Uncapped stop once (see
// GameSettingsPersistence). The live pacing path reads snapTargetFps()
// directly; the menu no longer exposes an unlock toggle.
inline int effectiveTargetFps(const Ps2TuningProfile &p, bool unlockFps)
{
    return unlockFps ? 0 : snapTargetFps(p.targetFps);
}

inline void sanitize(Ps2TuningProfile &p)
{
    using namespace Ps2TuningProfilePolicy;
    p.targetFps = snapTargetFps(p.targetFps);
    p.chunkBuildBudgetMs = clampInt(p.chunkBuildBudgetMs, 0, 16);
    p.generationBudgetUs = clampInt(p.generationBudgetUs, 0, 16000);
    p.generationFrameBudgetUs = clampInt(p.generationFrameBudgetUs, 0, 16000);
    p.populateBudgetUs = clampInt(p.populateBudgetUs, 0, 16000);
    p.lightingBudgetUs = clampInt(p.lightingBudgetUs, 0, 16000);
    p.lightingInteractiveBudgetUs = clampInt(p.lightingInteractiveBudgetUs, 0, 16000);
    p.lightingUpdatesPerFrame = clampInt(p.lightingUpdatesPerFrame, 16, 1024);
    p.streamingFrameBudgetUs = clampInt(p.streamingFrameBudgetUs, 0, 24000);
    p.generationStepsPerTick = clampInt(p.generationStepsPerTick, 1, 64);
    p.generationStepsPerFrame = clampInt(p.generationStepsPerFrame, 0, 32);
    p.generationSourceColumns = clampInt(p.generationSourceColumns, 1, 289);
    p.structureSourceColumns = clampInt(p.structureSourceColumns, 1, 289);
    p.populateStepsPerTick = clampInt(p.populateStepsPerTick, 1, 32);
    p.populateChunksPerTick = clampInt(p.populateChunksPerTick, 0, 4);

    p.chunkBuildBlocksPerStep = clampInt(p.chunkBuildBlocksPerStep, 64, 4096);
    p.chunkBuildStepUs = clampInt(p.chunkBuildStepUs, 0, 16000);
    p.maxRendererUpdatesPerFrame = clampInt(p.maxRendererUpdatesPerFrame, 1, 40);
    p.rendererUpdateCandidates = clampInt(p.rendererUpdateCandidates, 1, 128);
    p.urgentMeshBudgetMs = clampInt(p.urgentMeshBudgetMs, 0, 40);
    p.meshRamTargetBytes = clampU32(p.meshRamTargetBytes, 2u * 1024u * 1024u, 8u * 1024u * 1024u);
    p.meshRamHardBytes = clampU32(p.meshRamHardBytes, 4u * 1024u * 1024u, 10u * 1024u * 1024u);
    if (p.meshRamHardBytes < p.meshRamTargetBytes + 256u * 1024u)
        p.meshRamHardBytes = p.meshRamTargetBytes + 256u * 1024u;
    p.meshRamEmergencyFreeKb = clampU32(p.meshRamEmergencyFreeKb, 512u, 8192u);
    p.meshTrimSoftPerFrame = clampInt(p.meshTrimSoftPerFrame, 0, 16);
    p.meshTrimHardPerFrame = clampInt(p.meshTrimHardPerFrame, 0, 32);
    if (p.meshTrimHardPerFrame < p.meshTrimSoftPerFrame)
        p.meshTrimHardPerFrame = p.meshTrimSoftPerFrame;
    p.greedyMeshEnabled = p.greedyMeshEnabled ? 1 : 0;
    p.greedyMaxMerge = clampInt(p.greedyMaxMerge, 1, 16);
    p.greedySlicesPerStep = clampInt(p.greedySlicesPerStep, 1, 16);
    p.faceCullEyeMargin = clampFloat(p.faceCullEyeMargin, 0.0f, 16.0f);
    p.underwaterCullDistance = clampFloat(p.underwaterCullDistance, 8.0f, 64.0f);
    p.maxChunkUnloadsPerTick = clampInt(p.maxChunkUnloadsPerTick, 1, 8);
    p.minUnusedTicksBeforeUnload = clampInt(p.minUnusedTicksBeforeUnload, 0, 600);
    p.mpChunkPromotionsPerTick = clampInt(p.mpChunkPromotionsPerTick, 1, 8);

    p.maxParticlesPerLayer = clampInt(p.maxParticlesPerLayer, 0, 1024);
    p.randomDisplayProbes = clampInt(p.randomDisplayProbes, 0, 1000);
    p.dynamicTextureIntervalTicks = clampInt(p.dynamicTextureIntervalTicks, 0, 32);
    p.entityRenderRadius = clampFloat(p.entityRenderRadius, 8.0f, 64.0f);
    p.playerRenderRadius = clampFloat(p.playerRenderRadius, 16.0f, 96.0f);
    p.maxLiveMobs = clampInt(p.maxLiveMobs, 0, 32);
    p.mobSpawnIntervalTicks = clampInt(p.mobSpawnIntervalTicks, 1, 32);
    p.mobSpawnYBand = clampInt(p.mobSpawnYBand, 0, 64);
    p.pathfindBudgetPerTick = clampInt(p.pathfindBudgetPerTick, 0, 8);
    p.pathfindMaxNodes = clampInt(p.pathfindMaxNodes, 16, 1024);
    p.worldgenAnimalGroupMax = clampInt(p.worldgenAnimalGroupMax, 0, 8);
    p.worldgenAnimalLiveMax = clampInt(p.worldgenAnimalLiveMax, 0, 64);
    p.entityAiNearRadius = clampFloat(p.entityAiNearRadius, 4.0f, 48.0f);
    p.entityAiFarRadius = clampFloat(p.entityAiFarRadius, 16.0f, 96.0f);
    if (p.entityAiFarRadius <= p.entityAiNearRadius)
        p.entityAiFarRadius = p.entityAiNearRadius + 1.0f;
    p.entityAiMidDivisor = clampInt(p.entityAiMidDivisor, 1, 8);
    p.entityAiFarDivisor = clampInt(p.entityAiFarDivisor, 1, 8);
    if (p.entityAiFarDivisor < p.entityAiMidDivisor)
        p.entityAiFarDivisor = p.entityAiMidDivisor;
    p.randomBlockTicksPerChunk = clampInt(p.randomBlockTicksPerChunk, 0, 32);
    p.randomTickChunksPerTick = clampInt(p.randomTickChunksPerTick, 0, 25);

    p.fastWorldgen = p.fastWorldgen ? 1 : 0;
    p.caveSourceRadius = clampInt(p.caveSourceRadius, 0, 8);
    p.popWaterSprings = clampInt(p.popWaterSprings, 0, 50);
    p.popLavaSprings = clampInt(p.popLavaSprings, 0, 20);
    p.popDungeons = clampInt(p.popDungeons, 0, 8);
    p.popLakes = p.popLakes ? 1 : 0;
    p.popTreesMax = clampInt(p.popTreesMax, -1, 50);
    p.popGrassMax = clampInt(p.popGrassMax, -1, 50);
    p.popJungleHugeTrees = p.popJungleHugeTrees ? 1 : 0;
    p.popJungleVines = clampInt(p.popJungleVines, 0, 50);
    p.popDirtVeins = clampInt(p.popDirtVeins, 0, 40);
    p.popGravelVeins = clampInt(p.popGravelVeins, 0, 40);
    p.popSnowPass = p.popSnowPass ? 1 : 0;
    p.flowerAttempts = clampInt(p.flowerAttempts, 0, 128);
    p.tallGrassAttempts = clampInt(p.tallGrassAttempts, 0, 256);
    p.heightmapAmplitude = clampInt(p.heightmapAmplitude, 0, 64);
    p.heightmapBaseHeight = clampInt(p.heightmapBaseHeight, 32, 96);
    p.heightmapSeaLevel = clampInt(p.heightmapSeaLevel, 32, 96);
    if (p.heightmapSeaLevel > p.heightmapBaseHeight + 8)
        p.heightmapSeaLevel = p.heightmapBaseHeight + 8;
    p.heightmapFreezeTemp = clampFloat(p.heightmapFreezeTemp, -1.0f, 1.5f);

    p.nearPlane = clampFloat(p.nearPlane, 0.05f, 0.30f);
    p.depthNearBoost = clampFloat(p.depthNearBoost, 1.0f, 5.0f);
    p.rendererAabbMargin = clampFloat(p.rendererAabbMargin, 0.0f, 8.0f);
    p.cursorSize = clampInt(p.cursorSize, 8, 32);
    p.texturePartialUpload = p.texturePartialUpload ? 1 : 0;
}

// The PS2_FAST_WORLDGEN derived bundle (Ps2WorldTuning.h). The fast side is
// the compiled macro evaluation; the vanilla side is the header's documented
// non-fast ternary arms (cave radius 8, vanilla populate counts).
inline void applyFastWorldgenBundle(Ps2TuningProfile &p, bool fast)
{
    p.fastWorldgen = fast ? 1 : 0;
    if (fast)
    {
        p.caveSourceRadius = PS2_CAVE_SOURCE_RADIUS;
        p.popWaterSprings = PS2_POPULATE_WATER_SPRINGS;
        p.popLavaSprings = PS2_POPULATE_LAVA_SPRINGS;
        p.popDungeons = PS2_POPULATE_DUNGEONS;
        p.popLakes = PS2_POPULATE_LAKES;
        p.popTreesMax = PS2_POPULATE_TREES_PER_CHUNK_MAX;
        p.popGrassMax = PS2_POPULATE_GRASS_PER_CHUNK_MAX;
        p.popJungleHugeTrees = PS2_POPULATE_JUNGLE_HUGE_TREES;
        p.popJungleVines = PS2_POPULATE_JUNGLE_VINES;
        p.popDirtVeins = PS2_POPULATE_DIRT_VEINS;
        p.popGravelVeins = PS2_POPULATE_GRAVEL_VEINS;
        p.popSnowPass = PS2_POPULATE_SNOW_PASS;
        p.flowerAttempts = PS2_FLOWER_PLACEMENT_ATTEMPTS;
        p.tallGrassAttempts = PS2_TALL_GRASS_PLACEMENT_ATTEMPTS;
    }
    else
    {
        p.caveSourceRadius = 8;
        p.popWaterSprings = 50;
        p.popLavaSprings = 20;
        p.popDungeons = 8;
        p.popLakes = 1;
        p.popTreesMax = -1;
        p.popGrassMax = -1;
        p.popJungleHugeTrees = 1;
        p.popJungleVines = 50;
        p.popDirtVeins = 20;
        p.popGravelVeins = 10;
        p.popSnowPass = 1;
        p.flowerAttempts = 64;
        p.tallGrassAttempts = 128;
    }
}

// Order matters: ordinals are the Tuning menu preset-slider stops.
enum class Ps2TuningPreset
{
    Default,
    Performance,
    PerformancePlus,
    PerformanceExtreme,
    PerformanceLimit,
    Quality,
};

// Profile part of each preset. Performance Mode itself is GameSettings
// state the menu drives from the preset (there is no standalone toggle
// anymore); the Performance-family presets fix the profile side here
// (including Target FPS = Uncapped, which replaced the unlockFps toggle)
// and the menu applies the settings side. The three
// escalating tiers below Performance shape the live budgets harder and
// harder toward the frame-rate ceiling; every value stays inside the
// sanitize() ranges, so a tier can never imply an OOM-sized mesh arena or
// an unbounded drain. View distance is NOT a profile field: Performance,
// Plus and Extreme keep the rung-2 pin of Performance Mode, and Limit asks
// the menu to pin rung 1 through the same setOptionFloatValue path.
inline void applyPreset(Ps2TuningProfile &p, Ps2TuningPreset preset)
{
    p = ps2TuningCompiledDefaults();
    switch (preset)
    {
    case Ps2TuningPreset::Default:
        break;
    case Ps2TuningPreset::Performance:
        applyFastWorldgenBundle(p, true);
        p.targetFps = 0; // Uncapped (last stop); replaces the old unlockFps toggle
        break;
    case Ps2TuningPreset::PerformancePlus:
        applyFastWorldgenBundle(p, true);
        p.targetFps = 0;
        p.chunkBuildBudgetMs = 2;
        p.chunkBuildBlocksPerStep = 256;
        p.maxRendererUpdatesPerFrame = 6;
        p.rendererUpdateCandidates = 16;
        p.urgentMeshBudgetMs = 8;
        p.generationBudgetUs = 2000;
        p.generationFrameBudgetUs = 2000;
        p.populateBudgetUs = 2000;
        p.lightingBudgetUs = 1500;
        p.streamingFrameBudgetUs = 5000;
        p.generationStepsPerTick = 8;
        p.generationStepsPerFrame = 4;
        p.meshRamTargetBytes = 5u * 1024u * 1024u;
        p.maxParticlesPerLayer = 64;
        p.randomDisplayProbes = 64;
        p.dynamicTextureIntervalTicks = 16;
        p.entityRenderRadius = 16.0f;
        p.underwaterCullDistance = 24.0f;
        break;
    case Ps2TuningPreset::PerformanceExtreme:
        applyFastWorldgenBundle(p, true);
        p.targetFps = 0;
        p.chunkBuildBudgetMs = 1;
        p.chunkBuildBlocksPerStep = 128;
        p.maxRendererUpdatesPerFrame = 4;
        p.rendererUpdateCandidates = 12;
        p.urgentMeshBudgetMs = 6;
        p.generationBudgetUs = 1000;
        p.generationFrameBudgetUs = 1000;
        p.populateBudgetUs = 1000;
        p.lightingBudgetUs = 1000;
        p.streamingFrameBudgetUs = 3000;
        p.generationStepsPerTick = 8;
        p.generationStepsPerFrame = 2;
        p.populateStepsPerTick = 4;
        p.meshRamTargetBytes = 4u * 1024u * 1024u;
        p.maxParticlesPerLayer = 32;
        p.randomDisplayProbes = 32;
        p.dynamicTextureIntervalTicks = 24;
        p.entityRenderRadius = 12.0f;
        p.playerRenderRadius = 32.0f;
        p.maxLiveMobs = 2;
        p.mobSpawnIntervalTicks = 16;
        p.pathfindMaxNodes = 64;
        p.entityAiNearRadius = 12.0f;
        p.entityAiFarRadius = 24.0f;
        p.entityAiMidDivisor = 4;
        p.entityAiFarDivisor = 8;
        p.randomBlockTicksPerChunk = 4;
        p.randomTickChunksPerTick = 3;
        p.underwaterCullDistance = 16.0f;
        break;
    case Ps2TuningPreset::PerformanceLimit:
        applyFastWorldgenBundle(p, true);
        p.targetFps = 0;
        // Floors raised after hardware feedback: at 500us/2000us/1ms/2-updates
        // the streaming queues starved permanently while moving (holes that
        // never filled), which is not a trade worth making. Still the lowest
        // tier, now with enough slice to converge when standing still.
        p.chunkBuildBudgetMs = 2;
        p.chunkBuildBlocksPerStep = 64;
        p.maxRendererUpdatesPerFrame = 4;
        p.rendererUpdateCandidates = 8;
        p.urgentMeshBudgetMs = 4;
        p.generationBudgetUs = 1500;
        p.generationFrameBudgetUs = 1500;
        p.populateBudgetUs = 1500;
        p.lightingBudgetUs = 500;
        p.streamingFrameBudgetUs = 4000;
        p.generationStepsPerTick = 4;
        p.generationStepsPerFrame = 4;
        p.populateStepsPerTick = 2;
        p.meshRamTargetBytes = 2u * 1024u * 1024u;
        p.meshRamHardBytes = 4u * 1024u * 1024u;
        // 0 ticks = animated textures never update after the first frame.
        // Visible by design at this tier; every other tier keeps them moving.
        p.maxParticlesPerLayer = 16;
        p.randomDisplayProbes = 16;
        p.dynamicTextureIntervalTicks = 0;
        p.entityRenderRadius = 8.0f;
        p.playerRenderRadius = 24.0f;
        p.maxLiveMobs = 0;
        p.mobSpawnIntervalTicks = 32;
        p.mobSpawnYBand = 8;
        p.pathfindMaxNodes = 32;
        p.worldgenAnimalGroupMax = 1;
        p.worldgenAnimalLiveMax = 6;
        p.entityAiNearRadius = 8.0f;
        p.entityAiFarRadius = 16.0f;
        p.entityAiMidDivisor = 8;
        p.entityAiFarDivisor = 8;
        p.randomBlockTicksPerChunk = 2;
        p.randomTickChunksPerTick = 2;
        p.underwaterCullDistance = 8.0f;
        // Greedy merge deliberately stays at the compiled 2: Ps2MeshTuning.h
        // documents merged-quad bowing past that under the hyperbolic depth
        // mapping this build ships. FPS at the cost of terrain holes is not
        // the trade this preset makes.
        break;
    case Ps2TuningPreset::Quality:
        applyFastWorldgenBundle(p, false);
        break;
    }
    sanitize(p);
}

inline const char *presetName(Ps2TuningPreset preset)
{
    switch (preset)
    {
    case Ps2TuningPreset::Default: return "Default";
    case Ps2TuningPreset::Performance: return "Performance";
    case Ps2TuningPreset::PerformancePlus: return "Performance+";
    case Ps2TuningPreset::PerformanceExtreme: return "Performance Extreme";
    case Ps2TuningPreset::PerformanceLimit: return "Performance Limit";
    case Ps2TuningPreset::Quality: return "Quality / Vanilla Parity";
    }
    return "Custom";
}

// Returns the matching preset index (slider stop), or -1 (Custom).
inline int matchingPreset(const Ps2TuningProfile &p)
{
    static const Ps2TuningPreset kPresets[] = {
        Ps2TuningPreset::Default,
        Ps2TuningPreset::Performance,
        Ps2TuningPreset::PerformancePlus,
        Ps2TuningPreset::PerformanceExtreme,
        Ps2TuningPreset::PerformanceLimit,
        Ps2TuningPreset::Quality,
    };
    for (Ps2TuningPreset preset : kPresets)
    {
        Ps2TuningProfile candidate;
        applyPreset(candidate, preset);
        if (p == candidate)
            return static_cast<int>(preset);
    }
    return -1;
}
} // namespace Ps2TuningProfilePolicy

// ---- options.txt persistence (pure; GameSettingsPersistence feeds lines) ----
inline constexpr int kPs2TuningVersion = 1;
inline const char *const kPs2TuningVersionKey = "ps2TuningVersion";

namespace Ps2TuningProfilePolicy
{
// Strict whole-string parsers: trailing garbage or absurd magnitudes fail
// and the caller keeps the compiled default for that field.
inline bool parseIntStrict(const std::string &s, long &out)
{
    if (s.empty())
        return false;
    try
    {
        std::size_t used = 0;
        out = std::stol(s, &used);
        return used == s.size();
    }
    catch (...)
    {
        return false;
    }
}

inline bool parseFloatStrict(const std::string &s, float &out)
{
    if (s.empty())
        return false;
    try
    {
        std::size_t used = 0;
        out = std::stof(s, &used);
        if (used != s.size())
            return false;
    }
    catch (...)
    {
        return false;
    }
    // Reject NaN/Inf spellings that stof would accept.
    return out == out && out < 1.0e30f && out > -1.0e30f;
}

inline std::string formatFloat(float v)
{
    char buf[32];
    // %.9g round-trips a float through stof without locale dependence on the
    // platforms this path runs on (PS2 compact writer handles storage).
    std::snprintf(buf, sizeof(buf), "%.9g", static_cast<double>(v));
    return buf;
}
} // namespace Ps2TuningProfilePolicy

// Applies one "ps2TuningXxx" key. Returns false for unknown keys / bad
// values (default kept). Out-of-range values are clamped by sanitize().
inline bool ps2TuningApplyOption(Ps2TuningProfile &p, const std::string &key, const std::string &value)
{
    using namespace Ps2TuningProfilePolicy;
    long iv = 0;
    float fv = 0.0f;
    auto I = [&](int &f) { if (!parseIntStrict(value, iv)) return false; f = static_cast<int>(iv); return true; };
    auto U = [&](std::uint32_t &f) { if (!parseIntStrict(value, iv) || iv < 0) return false; f = static_cast<std::uint32_t>(iv); return true; };
    auto F = [&](float &f) { if (!parseFloatStrict(value, fv)) return false; f = fv; return true; };

    if (key == "ps2TuningTargetFps") return I(p.targetFps);
    if (key == "ps2TuningChunkBuildBudgetMs") return I(p.chunkBuildBudgetMs);
    if (key == "ps2TuningGenerationBudgetUs") return I(p.generationBudgetUs);
    if (key == "ps2TuningGenerationFrameBudgetUs") return I(p.generationFrameBudgetUs);
    if (key == "ps2TuningPopulateBudgetUs") return I(p.populateBudgetUs);
    if (key == "ps2TuningLightingBudgetUs") return I(p.lightingBudgetUs);
    if (key == "ps2TuningLightingInteractiveBudgetUs") return I(p.lightingInteractiveBudgetUs);
    if (key == "ps2TuningLightingUpdatesPerFrame") return I(p.lightingUpdatesPerFrame);
    if (key == "ps2TuningStreamingFrameBudgetUs") return I(p.streamingFrameBudgetUs);
    if (key == "ps2TuningGenerationStepsPerTick") return I(p.generationStepsPerTick);
    if (key == "ps2TuningGenerationStepsPerFrame") return I(p.generationStepsPerFrame);
    if (key == "ps2TuningGenerationSourceColumns") return I(p.generationSourceColumns);
    if (key == "ps2TuningStructureSourceColumns") return I(p.structureSourceColumns);
    if (key == "ps2TuningPopulateStepsPerTick") return I(p.populateStepsPerTick);
    if (key == "ps2TuningPopulateChunksPerTick") return I(p.populateChunksPerTick);
    if (key == "ps2TuningChunkBuildBlocksPerStep") return I(p.chunkBuildBlocksPerStep);
    if (key == "ps2TuningChunkBuildStepUs") return I(p.chunkBuildStepUs);
    if (key == "ps2TuningMaxRendererUpdatesPerFrame") return I(p.maxRendererUpdatesPerFrame);
    if (key == "ps2TuningRendererUpdateCandidates") return I(p.rendererUpdateCandidates);
    if (key == "ps2TuningUrgentMeshBudgetMs") return I(p.urgentMeshBudgetMs);
    if (key == "ps2TuningMeshRamTargetBytes") return U(p.meshRamTargetBytes);
    if (key == "ps2TuningMeshRamHardBytes") return U(p.meshRamHardBytes);
    if (key == "ps2TuningMeshRamEmergencyFreeKb") return U(p.meshRamEmergencyFreeKb);
    if (key == "ps2TuningMeshTrimSoftPerFrame") return I(p.meshTrimSoftPerFrame);
    if (key == "ps2TuningMeshTrimHardPerFrame") return I(p.meshTrimHardPerFrame);
    if (key == "ps2TuningGreedyMeshEnabled") return I(p.greedyMeshEnabled);
    if (key == "ps2TuningGreedyMaxMerge") return I(p.greedyMaxMerge);
    if (key == "ps2TuningGreedySlicesPerStep") return I(p.greedySlicesPerStep);
    if (key == "ps2TuningFaceCullEyeMargin") return F(p.faceCullEyeMargin);
    if (key == "ps2TuningUnderwaterCullDistance") return F(p.underwaterCullDistance);
    if (key == "ps2TuningMaxChunkUnloadsPerTick") return I(p.maxChunkUnloadsPerTick);
    if (key == "ps2TuningMinUnusedTicksBeforeUnload") return I(p.minUnusedTicksBeforeUnload);
    if (key == "ps2TuningMpChunkPromotionsPerTick") return I(p.mpChunkPromotionsPerTick);
    if (key == "ps2TuningMaxParticlesPerLayer") return I(p.maxParticlesPerLayer);
    if (key == "ps2TuningRandomDisplayProbes") return I(p.randomDisplayProbes);
    if (key == "ps2TuningDynamicTextureIntervalTicks") return I(p.dynamicTextureIntervalTicks);
    if (key == "ps2TuningEntityRenderRadius") return F(p.entityRenderRadius);
    if (key == "ps2TuningPlayerRenderRadius") return F(p.playerRenderRadius);
    if (key == "ps2TuningMaxLiveMobs") return I(p.maxLiveMobs);
    if (key == "ps2TuningMobSpawnIntervalTicks") return I(p.mobSpawnIntervalTicks);
    if (key == "ps2TuningMobSpawnYBand") return I(p.mobSpawnYBand);
    if (key == "ps2TuningPathfindBudgetPerTick") return I(p.pathfindBudgetPerTick);
    if (key == "ps2TuningPathfindMaxNodes") return I(p.pathfindMaxNodes);
    if (key == "ps2TuningWorldgenAnimalGroupMax") return I(p.worldgenAnimalGroupMax);
    if (key == "ps2TuningWorldgenAnimalLiveMax") return I(p.worldgenAnimalLiveMax);
    if (key == "ps2TuningEntityAiNearRadius") return F(p.entityAiNearRadius);
    if (key == "ps2TuningEntityAiFarRadius") return F(p.entityAiFarRadius);
    if (key == "ps2TuningEntityAiMidDivisor") return I(p.entityAiMidDivisor);
    if (key == "ps2TuningEntityAiFarDivisor") return I(p.entityAiFarDivisor);
    if (key == "ps2TuningRandomBlockTicksPerChunk") return I(p.randomBlockTicksPerChunk);
    if (key == "ps2TuningRandomTickChunksPerTick") return I(p.randomTickChunksPerTick);
    if (key == "ps2TuningFastWorldgen") return I(p.fastWorldgen);
    if (key == "ps2TuningCaveSourceRadius") return I(p.caveSourceRadius);
    if (key == "ps2TuningPopWaterSprings") return I(p.popWaterSprings);
    if (key == "ps2TuningPopLavaSprings") return I(p.popLavaSprings);
    if (key == "ps2TuningPopDungeons") return I(p.popDungeons);
    if (key == "ps2TuningPopLakes") return I(p.popLakes);
    if (key == "ps2TuningPopTreesMax") return I(p.popTreesMax);
    if (key == "ps2TuningPopGrassMax") return I(p.popGrassMax);
    if (key == "ps2TuningPopJungleHugeTrees") return I(p.popJungleHugeTrees);
    if (key == "ps2TuningPopJungleVines") return I(p.popJungleVines);
    if (key == "ps2TuningPopDirtVeins") return I(p.popDirtVeins);
    if (key == "ps2TuningPopGravelVeins") return I(p.popGravelVeins);
    if (key == "ps2TuningPopSnowPass") return I(p.popSnowPass);
    if (key == "ps2TuningFlowerAttempts") return I(p.flowerAttempts);
    if (key == "ps2TuningTallGrassAttempts") return I(p.tallGrassAttempts);
    if (key == "ps2TuningHeightmapAmplitude") return I(p.heightmapAmplitude);
    if (key == "ps2TuningHeightmapBaseHeight") return I(p.heightmapBaseHeight);
    if (key == "ps2TuningHeightmapSeaLevel") return I(p.heightmapSeaLevel);
    if (key == "ps2TuningHeightmapFreezeTemp") return F(p.heightmapFreezeTemp);
    if (key == "ps2TuningNearPlane") return F(p.nearPlane);
    if (key == "ps2TuningDepthNearBoost") return F(p.depthNearBoost);
    if (key == "ps2TuningRendererAabbMargin") return F(p.rendererAabbMargin);
    if (key == "ps2TuningCursorSize") return I(p.cursorSize);
    if (key == "ps2TuningTexturePartialUpload") return I(p.texturePartialUpload);
    return false;
}

inline std::vector<std::pair<std::string, std::string>> ps2TuningToOptionPairs(const Ps2TuningProfile &p)
{
    using namespace Ps2TuningProfilePolicy;
    std::vector<std::pair<std::string, std::string>> out;
    auto I = [&](const char *k, int v) { out.emplace_back(k, std::to_string(v)); };
    auto U = [&](const char *k, std::uint32_t v) { out.emplace_back(k, std::to_string(v)); };
    auto F = [&](const char *k, float v) { out.emplace_back(k, formatFloat(v)); };
    out.emplace_back(kPs2TuningVersionKey, std::to_string(kPs2TuningVersion));
    I("ps2TuningTargetFps", p.targetFps);
    I("ps2TuningChunkBuildBudgetMs", p.chunkBuildBudgetMs);
    I("ps2TuningGenerationBudgetUs", p.generationBudgetUs);
    I("ps2TuningGenerationFrameBudgetUs", p.generationFrameBudgetUs);
    I("ps2TuningPopulateBudgetUs", p.populateBudgetUs);
    I("ps2TuningLightingBudgetUs", p.lightingBudgetUs);
    I("ps2TuningLightingInteractiveBudgetUs", p.lightingInteractiveBudgetUs);
    I("ps2TuningLightingUpdatesPerFrame", p.lightingUpdatesPerFrame);
    I("ps2TuningStreamingFrameBudgetUs", p.streamingFrameBudgetUs);
    I("ps2TuningGenerationStepsPerTick", p.generationStepsPerTick);
    I("ps2TuningGenerationStepsPerFrame", p.generationStepsPerFrame);
    I("ps2TuningGenerationSourceColumns", p.generationSourceColumns);
    I("ps2TuningStructureSourceColumns", p.structureSourceColumns);
    I("ps2TuningPopulateStepsPerTick", p.populateStepsPerTick);
    I("ps2TuningPopulateChunksPerTick", p.populateChunksPerTick);
    I("ps2TuningChunkBuildBlocksPerStep", p.chunkBuildBlocksPerStep);
    I("ps2TuningChunkBuildStepUs", p.chunkBuildStepUs);
    I("ps2TuningMaxRendererUpdatesPerFrame", p.maxRendererUpdatesPerFrame);
    I("ps2TuningRendererUpdateCandidates", p.rendererUpdateCandidates);
    I("ps2TuningUrgentMeshBudgetMs", p.urgentMeshBudgetMs);
    U("ps2TuningMeshRamTargetBytes", p.meshRamTargetBytes);
    U("ps2TuningMeshRamHardBytes", p.meshRamHardBytes);
    U("ps2TuningMeshRamEmergencyFreeKb", p.meshRamEmergencyFreeKb);
    I("ps2TuningMeshTrimSoftPerFrame", p.meshTrimSoftPerFrame);
    I("ps2TuningMeshTrimHardPerFrame", p.meshTrimHardPerFrame);
    I("ps2TuningGreedyMeshEnabled", p.greedyMeshEnabled);
    I("ps2TuningGreedyMaxMerge", p.greedyMaxMerge);
    I("ps2TuningGreedySlicesPerStep", p.greedySlicesPerStep);
    F("ps2TuningFaceCullEyeMargin", p.faceCullEyeMargin);
    F("ps2TuningUnderwaterCullDistance", p.underwaterCullDistance);
    I("ps2TuningMaxChunkUnloadsPerTick", p.maxChunkUnloadsPerTick);
    I("ps2TuningMinUnusedTicksBeforeUnload", p.minUnusedTicksBeforeUnload);
    I("ps2TuningMpChunkPromotionsPerTick", p.mpChunkPromotionsPerTick);
    I("ps2TuningMaxParticlesPerLayer", p.maxParticlesPerLayer);
    I("ps2TuningRandomDisplayProbes", p.randomDisplayProbes);
    I("ps2TuningDynamicTextureIntervalTicks", p.dynamicTextureIntervalTicks);
    F("ps2TuningEntityRenderRadius", p.entityRenderRadius);
    F("ps2TuningPlayerRenderRadius", p.playerRenderRadius);
    I("ps2TuningMaxLiveMobs", p.maxLiveMobs);
    I("ps2TuningMobSpawnIntervalTicks", p.mobSpawnIntervalTicks);
    I("ps2TuningMobSpawnYBand", p.mobSpawnYBand);
    I("ps2TuningPathfindBudgetPerTick", p.pathfindBudgetPerTick);
    I("ps2TuningPathfindMaxNodes", p.pathfindMaxNodes);
    I("ps2TuningWorldgenAnimalGroupMax", p.worldgenAnimalGroupMax);
    I("ps2TuningWorldgenAnimalLiveMax", p.worldgenAnimalLiveMax);
    F("ps2TuningEntityAiNearRadius", p.entityAiNearRadius);
    F("ps2TuningEntityAiFarRadius", p.entityAiFarRadius);
    I("ps2TuningEntityAiMidDivisor", p.entityAiMidDivisor);
    I("ps2TuningEntityAiFarDivisor", p.entityAiFarDivisor);
    I("ps2TuningRandomBlockTicksPerChunk", p.randomBlockTicksPerChunk);
    I("ps2TuningRandomTickChunksPerTick", p.randomTickChunksPerTick);
    I("ps2TuningFastWorldgen", p.fastWorldgen);
    I("ps2TuningCaveSourceRadius", p.caveSourceRadius);
    I("ps2TuningPopWaterSprings", p.popWaterSprings);
    I("ps2TuningPopLavaSprings", p.popLavaSprings);
    I("ps2TuningPopDungeons", p.popDungeons);
    I("ps2TuningPopLakes", p.popLakes);
    I("ps2TuningPopTreesMax", p.popTreesMax);
    I("ps2TuningPopGrassMax", p.popGrassMax);
    I("ps2TuningPopJungleHugeTrees", p.popJungleHugeTrees);
    I("ps2TuningPopJungleVines", p.popJungleVines);
    I("ps2TuningPopDirtVeins", p.popDirtVeins);
    I("ps2TuningPopGravelVeins", p.popGravelVeins);
    I("ps2TuningPopSnowPass", p.popSnowPass);
    I("ps2TuningFlowerAttempts", p.flowerAttempts);
    I("ps2TuningTallGrassAttempts", p.tallGrassAttempts);
    I("ps2TuningHeightmapAmplitude", p.heightmapAmplitude);
    I("ps2TuningHeightmapBaseHeight", p.heightmapBaseHeight);
    I("ps2TuningHeightmapSeaLevel", p.heightmapSeaLevel);
    F("ps2TuningHeightmapFreezeTemp", p.heightmapFreezeTemp);
    F("ps2TuningNearPlane", p.nearPlane);
    F("ps2TuningDepthNearBoost", p.depthNearBoost);
    F("ps2TuningRendererAabbMargin", p.rendererAabbMargin);
    I("ps2TuningCursorSize", p.cursorSize);
    I("ps2TuningTexturePartialUpload", p.texturePartialUpload);
    return out;
}

// Loads collected ps2Tuning* pairs over the compiled defaults. A future
// version (greater than supported) is ignored wholesale so a newer build's
// file can never produce absurd values here. Returns false when ignored.
inline bool ps2TuningLoadFromOptionPairs(
    Ps2TuningProfile &p,
    const std::vector<std::pair<std::string, std::string>> &pairs)
{
    using namespace Ps2TuningProfilePolicy;
    long version = kPs2TuningVersion;
    for (const auto &kv : pairs)
    {
        if (kv.first == kPs2TuningVersionKey)
        {
            long v = 0;
            if (parseIntStrict(kv.second, v))
                version = v;
        }
    }
    if (version > kPs2TuningVersion)
        return false;
    p = ps2TuningCompiledDefaults();
    for (const auto &kv : pairs)
        ps2TuningApplyOption(p, kv.first, kv.second);
    sanitize(p);
    return true;
}
