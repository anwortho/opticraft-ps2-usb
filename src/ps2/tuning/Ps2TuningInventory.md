# PS2 Tuning — inventario exhaustivo y clasificación

Generado desde los 7 headers reales de `src/ps2/tuning/` (253 macros `PS2_*` únicas).
Consumo = uso directo de `PS2_*` o vía alias `PLATFORM_*` (`PlatformGameTuning.h`/`PlatformInputTuning.h`),
más `Ps2MeshMemoryPolicy.h` (policy pura). Clase: **a** = segura en caliente (lectura de valor por frame/tick),
**b** = aplica a chunks nuevos (worldgen), **c** = estructural/compile-time, **d** = obsoleta/duplicada/sin consumo.

Totales: a=95 (expuestos v1: 55), b=23 (expuestos v1: 19), c=129, d=6. Total=253.

## a — Live (runtime, read per frame/tick)

| Macro | Alias | Default (header) | Consumo (archivo:línea, muestra) | Expuesto v1 |
|---|---|---|---|---|
| `PS2_BLOCK_DESTROY_PARTICLE_GRID` | `PLATFORM_BLOCK_DESTROY_PARTICLE_GRID` | `2` @Ps2MeshTuning.h:502 | src/3ds/tuning/DsWorldTuning.h:947<br>src/3ds/tuning/DsWorldTuning.h:948<br>src/net/minecraft/src/EffectRenderer.cpp:215<br>src/net/minecraft/src/EffectRenderer.cpp:216<br>…+1 | no (queda macro) |
| `PS2_CHUNK_BUILD_BLOCKS_PER_STEP` | `PLATFORM_CHUNK_BUILD_BLOCKS_PER_STEP` | `512` @Ps2MeshTuning.h:427 | src/pc/minecraft/WorldRendererPcLegacy.cpp:90<br>src/ps2/minecraft/WorldRendererPs2.cpp:321<br>src/wii/tuning/WiiGameplayTuning.h:87 | YES |
| `PS2_CHUNK_BUILD_BUDGET_MS` | `PLATFORM_CHUNK_BUILD_BUDGET_MS` | `4` @Ps2MeshTuning.h:376 | src/3ds/tuning/DsWorldTuning.h:75<br>src/3ds/tuning/DsWorldTuning.h:87<br>src/3ds/tuning/DsWorldTuning.h:88<br>src/client/Minecraft.cpp:641<br>…+9 | YES |
| `PS2_CHUNK_BUILD_STEP_US` | `PLATFORM_CHUNK_BUILD_STEP_US` | `4000` @Ps2MeshTuning.h:395 | src/pc/minecraft/WorldRendererPcLegacy.cpp:54<br>src/pc/minecraft/WorldRendererPcLegacy.cpp:58<br>src/pc/render/PcLegacyMeshScheduler.cpp:63<br>src/ps2/minecraft/WorldRendererPs2.cpp:837<br>…+3 | YES |
| `PS2_CHUNK_BUILD_TIME_CHECK_BLOCKS` | `PLATFORM_CHUNK_BUILD_TIME_CHECK_BLOCKS` | `8` @Ps2MeshTuning.h:396 | src/pc/minecraft/WorldRendererPcLegacy.cpp:404<br>src/ps2/minecraft/WorldRendererPs2.cpp:50<br>src/ps2/minecraft/WorldRendererPs2.cpp:896 | no (queda macro) |
| `PS2_CURSOR_SIZE` | `PLATFORM_CURSOR_SIZE` | `16` @Ps2PresentationTuning.h:115 | src/net/minecraft/src/GuiScreen.cpp:229<br>src/net/minecraft/src/legacy/LegacySelectionCursor.cpp:115 | YES |
| `PS2_DEPTH_NEAR_BOOST` | `` | `1.0f` @Ps2PresentationTuning.h:83 | src/ps2/render/Ps2ClipGuard.h:187<br>src/ps2/render/Ps2ClipGuard.h:202<br>src/ps2/render/Ps2RenderTransform.cpp:18<br>src/ps2/render/Ps2RenderTransform.cpp:19<br>…+5 | YES |
| `PS2_DIRECT_CAMERA_MAX_DT` | `PLATFORM_DIRECT_CAMERA_MAX_DT` | `0.10f` @Ps2InputTuning.h:27 | src/net/minecraft/src/EntityRenderer.cpp:1322 | no (queda macro) |
| `PS2_DIRECT_CAMERA_REFERENCE_FPS` | `PLATFORM_DIRECT_CAMERA_REFERENCE_FPS` | `60.0f` @Ps2InputTuning.h:26 | src/net/minecraft/src/EntityRenderer.cpp:1337<br>src/net/minecraft/src/EntityRenderer.cpp:1366 | no (queda macro) |
| `PS2_DIRECT_CAMERA_SCALE` | `PLATFORM_DIRECT_CAMERA_SCALE` | `96.0f` @Ps2InputTuning.h:9 | src/net/minecraft/src/EntityRenderer.cpp:1334<br>src/net/minecraft/src/EntityRenderer.cpp:1365 | no (queda macro) |
| `PS2_DIRECT_MOVE_SCALE` | `PLATFORM_ANALOG_MOVE_SCALE` | `1.0f` @Ps2InputTuning.h:21 | src/net/minecraft/src/MovementInputFromOptions.cpp:229<br>src/net/minecraft/src/MovementInputFromOptions.cpp:230 | no (queda macro) |
| `PS2_DRAGON_COLLISION_TICK_DIVISOR` | `PLATFORM_DRAGON_COLLISION_TICK_DIVISOR` | `2` @Ps2WorldTuning.h:322 | src/3ds/tuning/DsWorldTuning.h:1040<br>src/3ds/tuning/DsWorldTuning.h:1041<br>src/net/minecraft/src/EntityDragon.cpp:327<br>src/wii/tuning/WiiWorldTuning.h:282<br>…+1 | no (queda macro) |
| `PS2_DYNAMIC_TEXTURE_INTERVAL_TICKS` | `PLATFORM_DYNAMIC_TEXTURE_INTERVAL_TICKS` | `8` @Ps2PresentationTuning.h:21 | src/3ds/tuning/DsWorldTuning.h:1024<br>src/3ds/tuning/DsWorldTuning.h:1025<br>src/client/Minecraft.cpp:2041<br>src/client/Minecraft.cpp:2042 | YES |
| `PS2_EMERGENCY_CHUNK_UNLOADS_PER_TICK` | `PLATFORM_EMERGENCY_CHUNK_UNLOADS_PER_TICK` | `2` @Ps2CoreTuning.h:160 | src/3ds/tuning/DsWorldTuning.h:133<br>src/3ds/tuning/DsWorldTuning.h:134<br>src/platform/chunks/ChunkMemoryPolicy.h:68 | no (queda macro) |
| `PS2_ENABLE_GREEDY_MESH` | `PLATFORM_ENABLE_GREEDY_MESH` | `1` @Ps2MeshTuning.h:451 | src/client/Minecraft.cpp:3413<br>src/client/Minecraft.cpp:3434<br>src/ps2/minecraft/WorldRendererPs2.cpp:744<br>src/ps2/minecraft/WorldRendererPs2.cpp:949<br>…+1 | YES |
| `PS2_END_MAX_ENDERMEN` | `PLATFORM_END_MAX_ENDERMEN` | `2` @Ps2WorldTuning.h:314 | src/3ds/tuning/DsWorldTuning.h:1036<br>src/3ds/tuning/DsWorldTuning.h:1037<br>src/net/minecraft/src/EntityEnderman.cpp:215<br>src/net/minecraft/src/EntityEnderman.cpp:225<br>…+3 | no (queda macro) |
| `PS2_ENTITY_AI_FAR_RADIUS_BLOCKS` | `PLATFORM_ENTITY_AI_FAR_RADIUS_BLOCKS` | `40.0f` @Ps2WorldTuning.h:144 | src/3ds/tuning/DsWorldTuning.h:278<br>src/3ds/tuning/DsWorldTuning.h:279<br>src/net/minecraft/src/EntityLiving.cpp:1807<br>src/wii/tuning/WiiWorldTuning.h:302<br>…+1 | YES |
| `PS2_ENTITY_AI_FAR_TICK_DIVISOR` | `PLATFORM_ENTITY_AI_FAR_TICK_DIVISOR` | `4` @Ps2WorldTuning.h:146 | src/3ds/tuning/DsWorldTuning.h:282<br>src/3ds/tuning/DsWorldTuning.h:283<br>src/net/minecraft/src/EntityLiving.cpp:1810<br>src/wii/tuning/WiiWorldTuning.h:306<br>…+1 | YES |
| `PS2_ENTITY_AI_MID_TICK_DIVISOR` | `PLATFORM_ENTITY_AI_MID_TICK_DIVISOR` | `2` @Ps2WorldTuning.h:145 | src/3ds/tuning/DsWorldTuning.h:280<br>src/3ds/tuning/DsWorldTuning.h:281<br>src/net/minecraft/src/EntityLiving.cpp:1812<br>src/wii/tuning/WiiWorldTuning.h:304<br>…+1 | YES |
| `PS2_ENTITY_AI_NEAR_RADIUS_BLOCKS` | `PLATFORM_ENTITY_AI_NEAR_RADIUS_BLOCKS` | `16.0f` @Ps2WorldTuning.h:143 | src/3ds/tuning/DsWorldTuning.h:276<br>src/3ds/tuning/DsWorldTuning.h:277<br>src/net/minecraft/src/EntityLiving.cpp:1808<br>src/wii/tuning/WiiWorldTuning.h:300<br>…+1 | YES |
| `PS2_ENTITY_FIRE_LAYER_STEP` | `` | `0.70f` @Ps2MeshTuning.h:513 | src/net/minecraft/src/Render.cpp:81 | no (queda macro) |
| `PS2_ENTITY_FIRE_MAX_LAYERS` | `` | `3` @Ps2MeshTuning.h:512 | src/net/minecraft/src/Render.cpp:88<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:174 | no (queda macro) |
| `PS2_ENTITY_PUSH_COLLISION_RADIUS_BLOCKS` | `PLATFORM_ENTITY_PUSH_COLLISION_RADIUS_BLOCKS` | `24.0f` @Ps2WorldTuning.h:193 | src/3ds/tuning/DsWorldTuning.h:256<br>src/3ds/tuning/DsWorldTuning.h:257<br>src/net/minecraft/src/EntityLiving.cpp:56<br>src/wii/tuning/WiiWorldTuning.h:344<br>…+1 | no (queda macro) |
| `PS2_ENTITY_RENDER_RADIUS_BLOCKS` | `PLATFORM_ENTITY_RENDER_RADIUS_BLOCKS` | `20.0f` @Ps2WorldTuning.h:167 | src/3ds/tuning/DsWorldTuning.h:238<br>src/3ds/tuning/DsWorldTuning.h:239<br>src/net/minecraft/src/RenderGlobal.cpp:725<br>src/wii/tuning/WiiWorldTuning.h:323<br>…+1 | YES |
| `PS2_FACE_CULL_EYE_MARGIN` | `PLATFORM_FACE_CULL_EYE_MARGIN` | `4.0f` @Ps2MeshTuning.h:170 | src/ps2/render/Ps2TerrainCommandBuild.cpp:50<br>src/ps2/render/Ps2TerrainSectionDraw.cpp:467<br>src/wii/render/WiiNativeDraw.cpp:657<br>src/wii/tuning/WiiStreamingTuning.h:146<br>…+1 | YES |
| `PS2_FAST_WORLDGEN` | `` | `1` @Ps2WorldTuning.h:375 | src/3ds/tuning/DsWorldTuning.h:545<br>src/3ds/tuning/DsWorldTuning.h:553 | no (queda macro) |
| `PS2_FLUID_FLOW_SEARCH_DEPTH` | `PLATFORM_FLUID_FLOW_SEARCH_DEPTH` | `2` @Ps2WorldTuning.h:220 | src/3ds/tuning/DsWorldTuning.h:866<br>src/3ds/tuning/DsWorldTuning.h:867<br>src/net/minecraft/src/BlockFlowing.cpp:133<br>src/net/minecraft/src/BlockFlowing.cpp:134<br>…+3 | no (queda macro) |
| `PS2_GENERATE_CHUNKS_PER_TICK` | `PLATFORM_GENERATE_CHUNKS_PER_TICK` | `1` @Ps2WorldTuning.h:708 | src/3ds/tuning/DsWorldTuning.h:514<br>src/3ds/tuning/DsWorldTuning.h:515<br>src/client/Minecraft.cpp:639<br>src/net/minecraft/src/ChunkProvider.cpp:1050<br>…+4 | no (queda macro) |
| `PS2_GENERATE_SYNC_RADIUS` | `PLATFORM_GENERATE_SYNC_RADIUS` | `0` @Ps2WorldTuning.h:707 | src/3ds/tuning/DsWorldTuning.h:512<br>src/3ds/tuning/DsWorldTuning.h:513<br>src/net/minecraft/src/ChunkProvider.cpp:1039<br>src/net/minecraft/src/ChunkProvider.cpp:1058<br>…+2 | no (queda macro) |
| `PS2_GENERATION_BUDGET_US` | `PLATFORM_GENERATION_BUDGET_US` | `4000` @Ps2WorldTuning.h:716 | src/net/minecraft/src/ChunkProvider.cpp:890<br>src/platform/world/StreamingFrameBudget.h:9 | YES |
| `PS2_GENERATION_FRAME_BUDGET_US` | `PLATFORM_GENERATION_FRAME_BUDGET_US` | `3000` @Ps2WorldTuning.h:723 | src/net/minecraft/src/ChunkProvider.cpp:899 | YES |
| `PS2_GENERATION_SOURCE_COLUMNS_PER_STEP` | `PLATFORM_GENERATION_SOURCE_COLUMNS_PER_STEP` | `16` @Ps2WorldTuning.h:767 | src/net/minecraft/src/ChunkProviderGenerate.cpp:414<br>src/net/minecraft/src/ChunkProviderGenerate.cpp:429<br>src/net/minecraft/src/ChunkProviderGenerate.h:91 | YES |
| `PS2_GENERATION_STEPS_PER_FRAME` | `PLATFORM_GENERATION_STEPS_PER_FRAME` | `8` @Ps2WorldTuning.h:722 | src/net/minecraft/src/ChunkProvider.cpp:895<br>src/net/minecraft/src/ChunkProvider.cpp:898<br>src/net/minecraft/src/ChunkProvider.h:59 | YES |
| `PS2_GENERATION_STEPS_PER_TICK` | `PLATFORM_GENERATION_STEPS_PER_TICK` | `16` @Ps2WorldTuning.h:710 | src/net/minecraft/src/ChunkProvider.cpp:1537 | YES |
| `PS2_GREEDY_MAX_MERGE` | `` | `2` @Ps2MeshTuning.h:477 | src/ps2/render/Ps2GreedyMesh.cpp:681 | YES |
| `PS2_GREEDY_SLICES_PER_STEP` | `` | `4` @Ps2MeshTuning.h:484 | src/ps2/diagnostics/Ps2OptimizationValidation.cpp:175<br>src/ps2/minecraft/WorldRendererPs2.cpp:775<br>src/ps2/minecraft/WorldRendererPs2.cpp:777 | YES |
| `PS2_LIGHTING_BUDGET_US` | `PLATFORM_LIGHTING_BUDGET_US` | `2500` @Ps2WorldTuning.h:614 | src/3ds/tuning/DsWorldTuning.h:215<br>src/3ds/tuning/DsWorldTuning.h:216<br>src/net/minecraft/src/World.cpp:4450<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:162<br>…+2 | YES |
| `PS2_LIGHTING_INTERACTIVE_BUDGET_US` | `PLATFORM_LIGHTING_INTERACTIVE_BUDGET_US` | `4000` @Ps2WorldTuning.h:615 | src/net/minecraft/src/World.cpp:4449<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:165 | no (queda macro) |
| `PS2_LIGHTING_INTERACTIVE_BURST` | `PLATFORM_LIGHTING_INTERACTIVE_BURST` | `2048` @Ps2WorldTuning.h:613 | src/3ds/tuning/DsWorldTuning.h:213<br>src/3ds/tuning/DsWorldTuning.h:214<br>src/net/minecraft/src/World.cpp:4428<br>src/net/minecraft/src/World.cpp:4430<br>…+4 | no (queda macro) |
| `PS2_LIGHTING_INTERACTIVE_QUEUE_MAX` | `PLATFORM_LIGHTING_INTERACTIVE_QUEUE_MAX` | `256` @Ps2WorldTuning.h:612 | src/3ds/tuning/DsWorldTuning.h:211<br>src/3ds/tuning/DsWorldTuning.h:212<br>src/net/minecraft/src/World.cpp:4429<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:163<br>…+3 | no (queda macro) |
| `PS2_LIGHTING_MERGE_SCAN` | `PLATFORM_LIGHTING_MERGE_SCAN` | `96` @Ps2WorldTuning.h:620 | src/3ds/tuning/DsWorldTuning.h:217<br>src/3ds/tuning/DsWorldTuning.h:218<br>src/net/minecraft/src/World.cpp:4805<br>src/platform/world/LightingQueueCellSet.h:15<br>…+2 | no (queda macro) |
| `PS2_LIGHTING_QUEUE_HARD_CAP` | `PLATFORM_LIGHTING_QUEUE_HARD_CAP` | `6144` @Ps2WorldTuning.h:624 | src/3ds/tuning/DsWorldTuning.h:219<br>src/3ds/tuning/DsWorldTuning.h:220<br>src/net/minecraft/src/World.cpp:4823<br>src/wii/tuning/WiiWorldTuning.h:198<br>…+1 | no (queda macro) |
| `PS2_LIGHTING_UPDATES_PER_FRAME` | `PLATFORM_LIGHTING_UPDATES_PER_FRAME` | `128 // vanilla 500` @Ps2WorldTuning.h:605 | src/3ds/tuning/DsWorldTuning.h:209<br>src/3ds/tuning/DsWorldTuning.h:210<br>src/net/minecraft/src/World.cpp:4422<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:162<br>…+2 | YES |
| `PS2_LOAD_TERRAIN_MIN_MS` | `` | `1200` @Ps2MeshTuning.h:382 | src/platform/tuning/PlatformClientTuning.h:11 | no (queda macro) |
| `PS2_LOAD_TERRAIN_WARMUP_MS` | `` | `2500` @Ps2MeshTuning.h:383 | src/platform/tuning/PlatformClientTuning.h:12 | no (queda macro) |
| `PS2_MAX_CHUNK_UNLOADS_PER_TICK` | `PLATFORM_MAX_CHUNK_UNLOADS_PER_TICK` | `1` @Ps2CoreTuning.h:155 | src/3ds/tuning/DsWorldTuning.h:131<br>src/3ds/tuning/DsWorldTuning.h:132<br>src/platform/chunks/ChunkMemoryPolicy.h:42<br>src/platform/chunks/ChunkMemoryPolicy.h:59<br>…+2 | YES |
| `PS2_MAX_LIVE_MOBS` | `PLATFORM_MAX_LIVE_MOBS` | `4` @Ps2WorldTuning.h:100 | src/3ds/tuning/DsWorldTuning.h:258<br>src/3ds/tuning/DsWorldTuning.h:259<br>src/net/minecraft/src/SpawnerAnimals.cpp:141<br>src/net/minecraft/src/SpawnerAnimals.cpp:151<br>…+5 | YES |
| `PS2_MAX_PARTICLES_PER_LAYER` | `PLATFORM_MAX_PARTICLES_PER_LAYER` | `128` @Ps2MeshTuning.h:503 | src/3ds/tuning/DsWorldTuning.h:949<br>src/3ds/tuning/DsWorldTuning.h:950<br>src/net/minecraft/src/EffectRenderer.cpp:44<br>src/net/minecraft/src/EffectRenderer.cpp:45<br>…+2 | YES |
| `PS2_MAX_RENDERED_SECTIONS_PER_PASS` | `PLATFORM_MAX_RENDERED_SECTIONS_PER_PASS` | `80` @Ps2MeshTuning.h:402 | src/net/minecraft/src/RenderGlobal.cpp:1720<br>src/net/minecraft/src/RenderGlobal.cpp:1721<br>src/net/minecraft/src/RenderGlobal.cpp:1730<br>src/net/minecraft/src/RenderGlobal.cpp:1765<br>…+6 | no (queda macro) |
| `PS2_MAX_RENDERER_UPDATES_PER_FRAME` | `PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME` | `10` @Ps2MeshTuning.h:251 | src/3ds/tuning/DsWorldTuning.h:24<br>src/3ds/tuning/DsWorldTuning.h:78<br>src/3ds/tuning/DsWorldTuning.h:79<br>src/client/Minecraft.cpp:640<br>…+13 | YES |
| `PS2_MAX_RETAINED_PACKED_MESH_BYTES` | `` | `(128 * 1024)` @Ps2MeshTuning.h:215 | src/net/minecraft/src/WorldRenderer.cpp:822 | no (queda macro) |
| `PS2_MAX_RETAINED_RAW_MESH_BYTES` | `` | `(128 * 1024)` @Ps2MeshTuning.h:214 | src/net/minecraft/src/WorldRenderer.cpp:816<br>src/ps2/minecraft/WorldRendererPs2.cpp:74<br>src/ps2/render/Ps2MeshStagingPool.cpp:52 | no (queda macro) |
| `PS2_MESH_RAM_EMERGENCY_FREE_KB` | `` | `2048u` @Ps2MeshTuning.h:231 | src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | YES |
| `PS2_MESH_RAM_HARD_BYTES` | `` | `(7680u * 1024u)` @Ps2MeshTuning.h:230 | src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | YES |
| `PS2_MESH_RAM_TARGET_BYTES` | `` | `(6u * 1024u * 1024u)` @Ps2MeshTuning.h:229 | src/ps2/minecraft/RenderGlobalPs2.cpp:95<br>src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | YES |
| `PS2_MESH_TRIM_HARD_MAX_PER_FRAME` | `` | `4` @Ps2MeshTuning.h:233 | src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | YES |
| `PS2_MESH_TRIM_KEEP_RADIUS_BLOCKS` | `` | `16.0f` @Ps2MeshTuning.h:234 | src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | no (queda macro) |
| `PS2_MESH_TRIM_SOFT_MAX_PER_FRAME` | `` | `2` @Ps2MeshTuning.h:232 | src/ps2/tuning/Ps2MeshMemoryPolicy.h (policy) | YES |
| `PS2_MIN_RENDERER_UPDATES_PER_FRAME` | `PLATFORM_MIN_RENDERER_UPDATES_PER_FRAME` | `4` @Ps2MeshTuning.h:299 | src/platform/GameDefaults.cpp:91 | no (queda macro) |
| `PS2_MIN_UNUSED_TICKS_BEFORE_UNLOAD` | `PLATFORM_MIN_UNUSED_TICKS_BEFORE_UNLOAD` | `60` @Ps2CoreTuning.h:161 | src/3ds/tuning/DsWorldTuning.h:135<br>src/3ds/tuning/DsWorldTuning.h:136<br>src/client/Minecraft.cpp:3234<br>src/platform/chunks/ChunkMemoryPolicy.h:43<br>…+4 | YES |
| `PS2_MOB_SPAWN_CHUNK_RADIUS` | `PLATFORM_MOB_SPAWN_CHUNK_RADIUS` | `PS2_VISIBLE_CHUNK_RADIUS` @Ps2WorldTuning.h:20 | src/net/minecraft/src/SpawnerAnimals.cpp:155 | no (queda macro) |
| `PS2_MOB_SPAWN_INTERVAL_TICKS` | `PLATFORM_MOB_SPAWN_INTERVAL_TICKS` | `8` @Ps2WorldTuning.h:308 | src/3ds/tuning/DsWorldTuning.h:264<br>src/3ds/tuning/DsWorldTuning.h:265<br>src/net/minecraft/src/SpawnerAnimals.cpp:141<br>src/net/minecraft/src/SpawnerAnimals.cpp:147<br>…+4 | YES |
| `PS2_MOB_SPAWN_Y_BAND` | `PLATFORM_MOB_SPAWN_Y_BAND` | `16` @Ps2WorldTuning.h:133 | src/3ds/tuning/DsWorldTuning.h:266<br>src/3ds/tuning/DsWorldTuning.h:267<br>src/net/minecraft/src/SpawnerAnimals.cpp:204<br>src/net/minecraft/src/SpawnerAnimals.cpp:205<br>…+6 | YES |
| `PS2_MP_CHUNK_PROMOTIONS_PER_TICK` | `PLATFORM_MP_CHUNK_PROMOTIONS_PER_TICK` | `2` @Ps2CoreTuning.h:173 | src/3ds/tuning/DsWorldTuning.h:423<br>src/3ds/tuning/DsWorldTuning.h:424<br>src/net/minecraft/src/WorldClient.cpp:1051<br>src/net/minecraft/src/WorldClient.cpp:1114<br>…+2 | YES |
| `PS2_MP_ENTITY_RETENTION_RADIUS_BLOCKS` | `PLATFORM_MP_ENTITY_RETENTION_RADIUS_BLOCKS` | `64.0f` @Ps2WorldTuning.h:182 | src/net/minecraft/src/WorldClient.cpp:1500<br>src/net/minecraft/src/WorldClient.cpp:1572<br>src/wii/tuning/WiiWorldTuning.h:395<br>src/wii/tuning/WiiWorldTuning.h:396 | no (queda macro) |
| `PS2_MP_MAX_PENDING_ENTITIES` | `PLATFORM_MP_MAX_PENDING_ENTITIES` | `128u` @Ps2WorldTuning.h:183 | src/net/minecraft/src/WorldClient.cpp:1533<br>src/wii/tuning/WiiWorldTuning.h:397<br>src/wii/tuning/WiiWorldTuning.h:398 | no (queda macro) |
| `PS2_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR` | `PLATFORM_MULTIPLAYER_REMOTE_LIVING_PHYSICS_TICK_DIVISOR` | `8` @Ps2WorldTuning.h:156 | src/3ds/tuning/DsWorldTuning.h:923<br>src/3ds/tuning/DsWorldTuning.h:924<br>src/net/minecraft/src/EntityLiving.cpp:1501<br>src/net/minecraft/src/EntityLiving.cpp:1552<br>…+9 | no (queda macro) |
| `PS2_NEAR_PLANE` | `PLATFORM_NEAR_PLANE` | `0.2f` @Ps2PresentationTuning.h:57 | src/net/minecraft/src/EntityRenderer.cpp:1081<br>src/net/minecraft/src/EntityRenderer.cpp:1087<br>src/net/minecraft/src/EntityRenderer.cpp:1160 | YES |
| `PS2_PARTICLE_BRIGHTNESS_INTERVAL` | `PLATFORM_PARTICLE_BRIGHTNESS_INTERVAL` | `4` @Ps2MeshTuning.h:501 | src/3ds/tuning/DsWorldTuning.h:945<br>src/3ds/tuning/DsWorldTuning.h:946<br>src/net/minecraft/src/EntityFX.cpp:269<br>src/net/minecraft/src/EntityFX.cpp:272<br>…+2 | no (queda macro) |
| `PS2_PATHFIND_BUDGET_PER_TICK` | `PLATFORM_PATHFIND_BUDGET_PER_TICK` | `1` @Ps2WorldTuning.h:296 | src/3ds/tuning/DsWorldTuning.h:260<br>src/3ds/tuning/DsWorldTuning.h:261<br>src/net/minecraft/src/World.cpp:3414<br>src/wii/tuning/WiiWorldTuning.h:262<br>…+1 | YES |
| `PS2_PATHFIND_MAX_NODES` | `PLATFORM_PATHFIND_MAX_NODES` | `128` @Ps2WorldTuning.h:297 | src/3ds/tuning/DsWorldTuning.h:262<br>src/3ds/tuning/DsWorldTuning.h:263<br>src/net/minecraft/src/Pathfinder.cpp:124<br>src/net/minecraft/src/Pathfinder.cpp:34<br>…+2 | YES |
| `PS2_PATH_SHORTCUT_TICK_DIVISOR` | `PLATFORM_PATH_SHORTCUT_TICK_DIVISOR` | `4` @Ps2WorldTuning.h:300 | src/3ds/tuning/DsWorldTuning.h:921<br>src/3ds/tuning/DsWorldTuning.h:922<br>src/net/minecraft/src/PathNavigate.cpp:194<br>src/net/minecraft/src/PathNavigate.cpp:197 | no (queda macro) |
| `PS2_PLAYER_RENDER_RADIUS_BLOCKS` | `PLATFORM_PLAYER_RENDER_RADIUS_BLOCKS` | `48.0f` @Ps2WorldTuning.h:173 | src/net/minecraft/src/RenderGlobal.cpp:724 | YES |
| `PS2_PREFETCH_CHUNKS_PER_STEP` | `PLATFORM_PREFETCH_CHUNKS_PER_STEP` | `1` @Ps2MeshTuning.h:439 | src/net/minecraft/src/EntityRenderer.cpp:174<br>src/wii/tuning/WiiStreamingTuning.h:30<br>src/wii/tuning/WiiStreamingTuning.h:31 | no (queda macro) |
| `PS2_PREFETCH_CHUNK_INTERVAL_FRAMES` | `PLATFORM_PREFETCH_CHUNK_INTERVAL_FRAMES` | `10` @Ps2MeshTuning.h:438 | src/net/minecraft/src/EntityRenderer.cpp:151<br>src/wii/tuning/WiiStreamingTuning.h:28<br>src/wii/tuning/WiiStreamingTuning.h:29 | no (queda macro) |
| `PS2_RAIN_SNOW_RENDER_RANGE` | `PLATFORM_RAIN_SNOW_RENDER_RANGE` | `4` @Ps2MeshTuning.h:517 | src/3ds/tuning/DsWorldTuning.h:539<br>src/3ds/tuning/DsWorldTuning.h:540<br>src/net/minecraft/src/EntityRenderer.cpp:2589<br>src/net/minecraft/src/EntityRenderer.cpp:2591 | no (queda macro) |
| `PS2_RAIN_SPLASH_PARTICLES_PER_TICK` | `` | `2` @Ps2MeshTuning.h:507 | src/net/minecraft/src/EntityRenderer.cpp:2384<br>src/net/minecraft/src/EntityRenderer.cpp:2385<br>src/ps2/diagnostics/Ps2OptimizationValidation.cpp:173 | no (queda macro) |
| `PS2_RANDOM_BLOCK_TICKS_PER_CHUNK` | `PLATFORM_RANDOM_BLOCK_TICKS_PER_CHUNK` | `8` @Ps2WorldTuning.h:21 | src/3ds/tuning/DsWorldTuning.h:227<br>src/3ds/tuning/DsWorldTuning.h:228<br>src/net/minecraft/src/World.cpp:5380<br>src/net/minecraft/src/World.cpp:5393<br>…+3 | YES |
| `PS2_RANDOM_DISPLAY_PROBES` | `PLATFORM_RANDOM_DISPLAY_PROBES` | `128` @Ps2WorldTuning.h:42 | src/3ds/tuning/DsWorldTuning.h:794<br>src/3ds/tuning/DsWorldTuning.h:795<br>src/net/minecraft/src/World.cpp:5559<br>src/net/minecraft/src/World.cpp:5560<br>…+1 | YES |
| `PS2_RANDOM_TICK_CHUNKS_PER_TICK` | `PLATFORM_RANDOM_TICK_CHUNKS_PER_TICK` | `5` @Ps2WorldTuning.h:70 | src/3ds/tuning/DsWorldTuning.h:229<br>src/3ds/tuning/DsWorldTuning.h:230<br>src/net/minecraft/src/World.cpp:5242<br>src/net/minecraft/src/World.cpp:5243<br>…+3 | YES |
| `PS2_RANDOM_TICK_CHUNK_RADIUS` | `PLATFORM_RANDOM_TICK_CHUNK_RADIUS` | `PS2_VISIBLE_CHUNK_RADIUS` @Ps2WorldTuning.h:19 | src/3ds/tuning/DsWorldTuning.h:225<br>src/3ds/tuning/DsWorldTuning.h:226<br>src/net/minecraft/src/World.cpp:5101<br>src/wii/tuning/WiiWorldTuning.h:240<br>…+1 | no (queda macro) |
| `PS2_RENDERER_AABB_MARGIN` | `PLATFORM_RENDERER_AABB_MARGIN` | `1.0f` @Ps2PresentationTuning.h:91 | src/net/minecraft/src/WorldRenderer.cpp:28<br>src/net/minecraft/src/WorldRenderer.cpp:61<br>src/wii/tuning/WiiWorldTuning.h:59<br>src/wii/tuning/WiiWorldTuning.h:60 | YES |
| `PS2_RENDERER_UPDATE_CANDIDATES_PER_FRAME` | `PLATFORM_RENDERER_UPDATE_CANDIDATES_PER_FRAME` | `32` @Ps2MeshTuning.h:337 | src/3ds/tuning/DsWorldTuning.h:85<br>src/3ds/tuning/DsWorldTuning.h:86<br>src/net/minecraft/src/RenderGlobal.cpp:2572<br>src/wii/tuning/WiiFrameTuning.h:112<br>…+1 | YES |
| `PS2_SHEEP_WOOL_LOD_DISTANCE_SQ` | `PLATFORM_SHEEP_WOOL_LOD_DISTANCE_SQ` | `256.0f` @Ps2WorldTuning.h:188 | src/3ds/tuning/DsWorldTuning.h:925<br>src/3ds/tuning/DsWorldTuning.h:926<br>src/net/minecraft/src/RenderSheep.cpp:46<br>src/net/minecraft/src/RenderSheep.cpp:47<br>…+1 | no (queda macro) |
| `PS2_SKIP_TRANSPARENT_WORLD_PASS` | `PLATFORM_SKIP_TRANSPARENT_WORLD_PASS` | `0` @Ps2MeshTuning.h:444 | src/net/minecraft/src/EntityRenderer.cpp:2246<br>src/net/minecraft/src/EntityRenderer.cpp:2247<br>src/net/minecraft/src/RenderGlobal.cpp:1550<br>src/ps2/minecraft/WorldRendererPs2.cpp:692 | no (queda macro) |
| `PS2_STREAMING_FRAME_BUDGET_US` | `PLATFORM_STREAMING_FRAME_BUDGET_US` | `8000` @Ps2WorldTuning.h:741 | src/3ds/tuning/DsWorldTuning.h:530<br>src/3ds/tuning/DsWorldTuning.h:531<br>src/net/minecraft/src/ChunkProvider.cpp:493<br>src/platform/world/StreamingFrameBudget.cpp:11<br>…+5 | YES |
| `PS2_STRUCTURE_SOURCE_COLUMNS_PER_STEP` | `PLATFORM_STRUCTURE_SOURCE_COLUMNS_PER_STEP` | `289` @Ps2WorldTuning.h:778 | src/net/minecraft/src/ChunkProviderGenerate.cpp:450 | YES |
| `PS2_TARGET_FPS` | `` | `0` @Ps2CoreTuning.h:218<br>`30` @Ps2CoreTuning.h:220 | src/ps2/lwjgl/Display_ps2.cpp:786<br>src/wii/tuning/WiiFrameTuning.h:37 | YES |
| `PS2_TEXTURE_PARTIAL_UPLOAD` | `` | `1` @Ps2MeshTuning.h:544 | src/ps2/render/Ps2Texture.cpp:1047<br>src/ps2/render/Ps2Texture.cpp:1082<br>src/ps2/render/Ps2Texture.cpp:21<br>src/ps2/render/Ps2Texture.cpp:470<br>…+3 | YES |
| `PS2_UNDERWATER_TRANSLUCENT_CULL_DISTANCE` | `` | `32.0f` @Ps2MeshTuning.h:410 | src/net/minecraft/src/RenderGlobal.cpp:1592 | YES |
| `PS2_URGENT_MESH_BUDGET_MS` | `PLATFORM_URGENT_MESH_BUDGET_MS` | `14` @Ps2MeshTuning.h:278 | src/3ds/tuning/DsWorldTuning.h:95<br>src/3ds/tuning/DsWorldTuning.h:96<br>src/net/minecraft/src/RenderGlobal.cpp:2645<br>src/net/minecraft/src/RenderGlobal.cpp:2698<br>…+4 | YES |
| `PS2_URGENT_MESH_DISTANCE_SQ` | `PLATFORM_URGENT_MESH_DISTANCE_SQ` | `1024.0f` @Ps2MeshTuning.h:269 | src/3ds/tuning/DsWorldTuning.h:93<br>src/3ds/tuning/DsWorldTuning.h:94<br>src/net/minecraft/src/RenderGlobal.cpp:3238<br>src/net/minecraft/src/RenderGlobal.cpp:3241<br>…+3 | no (queda macro) |
| `PS2_URGENT_MESH_STEP_CAP` | `PLATFORM_URGENT_MESH_STEP_CAP` | `32` @Ps2MeshTuning.h:281 | src/net/minecraft/src/RenderGlobal.cpp:2697<br>src/net/minecraft/src/RenderGlobal.cpp:2737 | no (queda macro) |
| `PS2_WORLDGEN_ANIMAL_GROUP_MAX` | `PLATFORM_WORLDGEN_ANIMAL_GROUP_MAX` | `2` @Ps2WorldTuning.h:111 | src/3ds/tuning/DsWorldTuning.h:1048<br>src/3ds/tuning/DsWorldTuning.h:1049<br>src/net/minecraft/src/SpawnerAnimals.cpp:412<br>src/net/minecraft/src/SpawnerAnimals.cpp:413 | YES |
| `PS2_WORLDGEN_ANIMAL_LIVE_MAX` | `PLATFORM_WORLDGEN_ANIMAL_LIVE_MAX` | `12` @Ps2WorldTuning.h:112 | src/3ds/tuning/DsWorldTuning.h:1050<br>src/3ds/tuning/DsWorldTuning.h:1051<br>src/net/minecraft/src/SpawnerAnimals.cpp:388<br>src/net/minecraft/src/SpawnerAnimals.cpp:389 | YES |

## b — New chunks only (worldgen)

| Macro | Alias | Default (header) | Consumo (muestra) | Expuesto v1 |
|---|---|---|---|---|
| `PS2_CAVE_RARITY` | `PLATFORM_CAVE_RARITY` | `15` @Ps2WorldTuning.h:396 | src/net/minecraft/src/MapGenCaves.cpp:243 | no (queda macro) |
| `PS2_CAVE_SOURCE_RADIUS` | `PLATFORM_CAVE_SOURCE_RADIUS` | `3` @Ps2WorldTuning.h:391<br>`8` @Ps2WorldTuning.h:393 | src/3ds/tuning/DsWorldTuning.h:621<br>src/3ds/tuning/DsWorldTuning.h:622<br>src/net/minecraft/src/MapGenBase.cpp:18<br>src/net/minecraft/src/MapGenBase.cpp:19<br>…+3 | YES |
| `PS2_FLOWER_PLACEMENT_ATTEMPTS` | `PLATFORM_FLOWER_PLACEMENT_ATTEMPTS` | `(PS2_FAST_WORLDGEN ? 16 : 64)` @Ps2WorldTuning.h:542 | src/3ds/tuning/DsWorldTuning.h:719<br>src/3ds/tuning/DsWorldTuning.h:720<br>src/net/minecraft/src/WorldGenFlowers.cpp:18<br>src/net/minecraft/src/WorldGenFlowers.cpp:20<br>…+2 | YES |
| `PS2_HEIGHTMAP_AMPLITUDE` | `PLATFORM_HEIGHTMAP_AMPLITUDE` | `28` @Ps2WorldTuning.h:498 | src/3ds/tuning/DsWorldTuning.h:605<br>src/3ds/tuning/DsWorldTuning.h:606<br>src/net/minecraft/src/ChunkProviderGenerateLite.cpp:118<br>src/wii/tuning/WiiGameplayTuning.h:50<br>…+1 | YES |
| `PS2_HEIGHTMAP_BASE_HEIGHT` | `PLATFORM_HEIGHTMAP_BASE_HEIGHT` | `64` @Ps2WorldTuning.h:494 | src/3ds/tuning/DsWorldTuning.h:603<br>src/3ds/tuning/DsWorldTuning.h:604<br>src/net/minecraft/src/ChunkProviderGenerateLite.cpp:117<br>src/wii/tuning/WiiGameplayTuning.h:48<br>…+1 | YES |
| `PS2_HEIGHTMAP_FREEZE_TEMP` | `PLATFORM_HEIGHTMAP_FREEZE_TEMP` | `0.35f` @Ps2WorldTuning.h:504 | src/3ds/tuning/DsWorldTuning.h:607<br>src/3ds/tuning/DsWorldTuning.h:608<br>src/net/minecraft/src/ChunkProviderGenerateLite.cpp:392<br>src/net/minecraft/src/ChunkProviderGenerateLite.cpp:394<br>…+2 | YES |
| `PS2_HEIGHTMAP_SEA_LEVEL` | `PLATFORM_HEIGHTMAP_SEA_LEVEL` | `63` @Ps2WorldTuning.h:492 | src/3ds/tuning/DsWorldTuning.h:601<br>src/3ds/tuning/DsWorldTuning.h:602<br>src/net/minecraft/src/ChunkProviderGenerateLite.cpp:262<br>src/wii/tuning/WiiGameplayTuning.h:46<br>…+1 | YES |
| `PS2_POPULATE_BUDGET_US` | `PLATFORM_POPULATE_BUDGET_US` | `4000` @Ps2WorldTuning.h:692 | src/3ds/tuning/DsWorldTuning.h:526<br>src/3ds/tuning/DsWorldTuning.h:527<br>src/net/minecraft/src/ChunkProvider.cpp:1416<br>src/net/minecraft/src/ChunkProvider.cpp:1420<br>…+5 | no (queda macro) |
| `PS2_POPULATE_CHUNKS_PER_TICK` | `PLATFORM_POPULATE_CHUNKS_PER_TICK` | `1` @Ps2WorldTuning.h:686 | src/3ds/tuning/DsWorldTuning.h:520<br>src/3ds/tuning/DsWorldTuning.h:521<br>src/net/minecraft/src/ChunkProvider.cpp:1392<br>src/net/minecraft/src/ChunkProvider.h:107<br>…+2 | no (queda macro) |
| `PS2_POPULATE_DIRT_VEINS` | `PLATFORM_POPULATE_DIRT_VEINS` | `(PS2_FAST_WORLDGEN ? 4 : 20)` @Ps2WorldTuning.h:589 | src/3ds/tuning/DsWorldTuning.h:733<br>src/3ds/tuning/DsWorldTuning.h:734<br>src/net/minecraft/src/BiomeDecorator.cpp:221<br>src/net/minecraft/src/BiomeDecorator.cpp:261<br>…+2 | YES |
| `PS2_POPULATE_DUNGEONS` | `PLATFORM_POPULATE_DUNGEONS` | `(PS2_FAST_WORLDGEN ? 2 : 8)` @Ps2WorldTuning.h:524 | src/3ds/tuning/DsWorldTuning.h:715<br>src/3ds/tuning/DsWorldTuning.h:716<br>src/net/minecraft/src/ChunkProviderGenerate.cpp:1143<br>src/net/minecraft/src/ChunkProviderGeneratePopulateIncremental.cpp:158<br>…+2 | YES |
| `PS2_POPULATE_GRASS_PER_CHUNK_MAX` | `PLATFORM_POPULATE_GRASS_PER_CHUNK_MAX` | `(PS2_FAST_WORLDGEN ? 2 : -1)` @Ps2WorldTuning.h:567 | src/3ds/tuning/DsWorldTuning.h:725<br>src/3ds/tuning/DsWorldTuning.h:726<br>src/net/minecraft/src/BiomeDecorator.cpp:485 | YES |
| `PS2_POPULATE_GRAVEL_VEINS` | `PLATFORM_POPULATE_GRAVEL_VEINS` | `(PS2_FAST_WORLDGEN ? 2 : 10)` @Ps2WorldTuning.h:592 | src/3ds/tuning/DsWorldTuning.h:735<br>src/3ds/tuning/DsWorldTuning.h:736<br>src/net/minecraft/src/BiomeDecorator.cpp:222<br>src/net/minecraft/src/BiomeDecorator.cpp:264<br>…+2 | YES |
| `PS2_POPULATE_JUNGLE_HUGE_TREES` | `PLATFORM_POPULATE_JUNGLE_HUGE_TREES` | `(PS2_FAST_WORLDGEN ? 0 : 1)` @Ps2WorldTuning.h:573 | src/3ds/tuning/DsWorldTuning.h:727<br>src/3ds/tuning/DsWorldTuning.h:728<br>src/net/minecraft/src/BiomeGenJungle.cpp:50 | YES |
| `PS2_POPULATE_JUNGLE_VINES` | `PLATFORM_POPULATE_JUNGLE_VINES` | `(PS2_FAST_WORLDGEN ? 8 : 50)` @Ps2WorldTuning.h:578 | src/3ds/tuning/DsWorldTuning.h:729<br>src/3ds/tuning/DsWorldTuning.h:730<br>src/net/minecraft/src/BiomeGenJungle.cpp:88 | YES |
| `PS2_POPULATE_LAKES` | `PLATFORM_POPULATE_LAKES` | `(PS2_FAST_WORLDGEN ? 0 : 1)` @Ps2WorldTuning.h:530 | src/3ds/tuning/DsWorldTuning.h:717<br>src/3ds/tuning/DsWorldTuning.h:718<br>src/net/minecraft/src/ChunkProviderGenerate.cpp:1118<br>src/net/minecraft/src/ChunkProviderGenerate.cpp:1136<br>…+5 | YES |
| `PS2_POPULATE_LAVA_SPRINGS` | `PLATFORM_POPULATE_LAVA_SPRINGS` | `(PS2_FAST_WORLDGEN ? 2 : 20)` @Ps2WorldTuning.h:518 | src/3ds/tuning/DsWorldTuning.h:713<br>src/3ds/tuning/DsWorldTuning.h:714<br>src/net/minecraft/src/BiomeDecorator.cpp:603<br>src/wii/tuning/WiiWorldTuning.h:670<br>…+1 | YES |
| `PS2_POPULATE_MESH_DEFER_DISTANCE_SQ` | `PLATFORM_POPULATE_MESH_DEFER_DISTANCE_SQ` | `(PS2_CHUNK_LOCAL_DECORATION ? 1.0e12f : 1024.0f)` @Ps2MeshTuning.h:298 | src/3ds/tuning/DsWorldTuning.h:703<br>src/3ds/tuning/DsWorldTuning.h:704<br>src/net/minecraft/src/RenderGlobal.cpp:2548<br>src/wii/tuning/WiiWorldTuning.h:628<br>…+2 | no (queda macro) |
| `PS2_POPULATE_SNOW_PASS` | `PLATFORM_POPULATE_SNOW_PASS` | `(PS2_FAST_WORLDGEN ? 0 : 1)` @Ps2WorldTuning.h:597 | src/3ds/tuning/DsWorldTuning.h:737<br>src/3ds/tuning/DsWorldTuning.h:738<br>src/net/minecraft/src/ChunkProviderGenerate.cpp:1181<br>src/net/minecraft/src/ChunkProviderGeneratePopulateIncremental.cpp:248<br>…+2 | YES |
| `PS2_POPULATE_STEPS_PER_TICK` | `PLATFORM_POPULATE_STEPS_PER_TICK` | `8` @Ps2WorldTuning.h:691 | src/3ds/tuning/DsWorldTuning.h:522<br>src/3ds/tuning/DsWorldTuning.h:523<br>src/net/minecraft/src/ChunkProvider.cpp:1592<br>src/wii/tuning/WiiWorldTuning.h:469<br>…+1 | no (queda macro) |
| `PS2_POPULATE_TREES_PER_CHUNK_MAX` | `PLATFORM_POPULATE_TREES_PER_CHUNK_MAX` | `(PS2_FAST_WORLDGEN ? 2 : -1)` @Ps2WorldTuning.h:558 | src/3ds/tuning/DsWorldTuning.h:723<br>src/3ds/tuning/DsWorldTuning.h:724<br>src/net/minecraft/src/BiomeDecorator.cpp:368<br>src/net/minecraft/src/BiomeDecorator.cpp:373<br>…+7 | YES |
| `PS2_POPULATE_WATER_SPRINGS` | `PLATFORM_POPULATE_WATER_SPRINGS` | `(PS2_FAST_WORLDGEN ? 4 : 50)` @Ps2WorldTuning.h:515 | src/3ds/tuning/DsWorldTuning.h:711<br>src/3ds/tuning/DsWorldTuning.h:712<br>src/net/minecraft/src/BiomeDecorator.cpp:593<br>src/wii/tuning/WiiWorldTuning.h:668<br>…+1 | YES |
| `PS2_TALL_GRASS_PLACEMENT_ATTEMPTS` | `PLATFORM_TALL_GRASS_PLACEMENT_ATTEMPTS` | `(PS2_FAST_WORLDGEN ? 32 : 128)` @Ps2WorldTuning.h:545 | src/3ds/tuning/DsWorldTuning.h:721<br>src/3ds/tuning/DsWorldTuning.h:722<br>src/net/minecraft/src/WorldGenTallGrass.cpp:22<br>src/net/minecraft/src/WorldGenTallGrass.cpp:24<br>…+2 | YES |

## c — Structural / compile-time (build-time only, tema de menú informativo)

| Macro | Alias | Default (header) | Motivo |
|---|---|---|---|
| `PS2_BATCH_2D_SPRITES` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_BATCH_INITIAL_SKYLIGHT_RENDER_UPDATES` | `PLATFORM_BATCH_INITIAL_SKYLIGHT_RENDER_UPDATES` | `1` | #if/array-size/typedef — see header comment |
| `PS2_BATCH_POPULATION_LIGHTING` | `PLATFORM_BATCH_POPULATION_LIGHTING` | `1` | #if/array-size/typedef — see header comment |
| `PS2_BULK_GENERATED_CHUNK_IMPORT` | `PLATFORM_BULK_GENERATED_CHUNK_IMPORT` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CACHE_ENTITY_CHUNK_EXISTENCE` | `PLATFORM_CACHE_ENTITY_CHUNK_EXISTENCE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CACHE_LEGACY_HINT_TEXT` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CACHE_RANDOM_DISPLAY_CHUNKS` | `PLATFORM_CACHE_RANDOM_DISPLAY_CHUNKS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CACHE_RANDOM_TICK_CHUNKS` | `PLATFORM_CACHE_RANDOM_TICK_CHUNKS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CACHE_SPAWN_CHUNKS` | `PLATFORM_CACHE_SPAWN_CHUNKS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CENTER_VERTICAL_RENDERERS` | `PLATFORM_CENTER_VERTICAL_RENDERERS` | `1` | renderer grid layout |
| `PS2_CHUNK_CACHE_RADIUS` | `PLATFORM_CHUNK_CACHE_RADIUS` | `2` | #if/array-size/typedef — see header comment |
| `PS2_CHUNK_LOCAL_DECORATION` | `PLATFORM_CHUNK_LOCAL_DECORATION` | `(PS2_FAST_WORLDGEN ? 1 : 0)` | #if member/stage in provider |
| `PS2_CHUNK_MAP_RESERVE` | `PLATFORM_CHUNK_MAP_RESERVE` | `240` | hash reserve hint at world creation |
| `PS2_CHUNK_UNLOAD_RADIUS` | `PLATFORM_CHUNK_UNLOAD_RADIUS` | `3` | #if/array-size/typedef — see header comment |
| `PS2_COALESCE_MESH_REBUILDS` | `PLATFORM_COALESCE_MESH_REBUILDS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CPU_SECTION_OCCLUSION` | `PLATFORM_CPU_SECTION_OCCLUSION` | `0` | #if/array-size/typedef — see header comment |
| `PS2_CULL_MISSING_CHUNK_BOUNDARY_FACES` | `PLATFORM_CULL_MISSING_CHUNK_BOUNDARY_FACES` | `1` | #if/array-size/typedef — see header comment |
| `PS2_CURSOR_TEXTURE` | `PLATFORM_CURSOR_TEXTURE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_DEFAULT_RENDER_DISTANCE` | `PLATFORM_DEFAULT_RENDER_DISTANCE` | `3` | #if/array-size/typedef — see header comment |
| `PS2_DEFER_MESH_DURING_POPULATE` | `PLATFORM_DEFER_MESH_DURING_POPULATE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_DIRECT_CAMERA_INVERT_X` | `PLATFORM_DIRECT_CAMERA_INVERT_X` | `0` | #if/array-size/typedef — see header comment |
| `PS2_DIRECT_CAMERA_INVERT_Y` | `PLATFORM_DIRECT_CAMERA_INVERT_Y` | `0` | #if/array-size/typedef — see header comment |
| `PS2_DIRECT_PAD_CAMERA` | `PLATFORM_DIRECT_CAMERA_ENABLED` | `1` | #if/array-size/typedef — see header comment |
| `PS2_DIRECT_PAD_MOVEMENT` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_DIRECT_VU1_TERRAIN` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_DISABLE_RUNTIME_AUTOSAVE` | `PLATFORM_DISABLE_RUNTIME_AUTOSAVE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_EARLY_COLLISION_EXIT` | `PLATFORM_EARLY_COLLISION_EXIT` | `1` | #if/array-size/typedef — see header comment |
| `PS2_EARLY_UNIT_CUBE_COLLISION_TEST` | `PLATFORM_EARLY_UNIT_CUBE_COLLISION_TEST` | `1` | #if/array-size/typedef — see header comment |
| `PS2_ENABLE_BLOCK_BREAK_OVERLAY` | `PLATFORM_ENABLE_BLOCK_BREAK_OVERLAY` | `1` | #if/array-size/typedef — see header comment |
| `PS2_ENABLE_BLOCK_RAYTRACE` | `PLATFORM_ENABLE_BLOCK_RAYTRACE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_ENABLE_CHUNK_PREFETCH` | `PLATFORM_ENABLE_CHUNK_PREFETCH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_ENABLE_SKY_STARS` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_ENDERMAN_TELEPORT_PARTICLES` | `PLATFORM_ENDERMAN_TELEPORT_PARTICLES` | `0` | #if/array-size/typedef — see header comment |
| `PS2_END_RESIDENT_CHUNK_RADIUS` | `PLATFORM_END_RESIDENT_CHUNK_RADIUS` | `5` | #if/array-size/typedef — see header comment |
| `PS2_ENTITY_QUERY_CACHE` | `PLATFORM_ENTITY_QUERY_CACHE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FACE_BUCKET_CULL` | `PLATFORM_FACE_BUCKET_CULL` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_BIOME_SOURCE` | `PLATFORM_FAST_BIOME_SOURCE` | `1` | WorldChunkManagerFast whole-TU #if |
| `PS2_FAST_BLOCK_COLLISIONS` | `PLATFORM_FAST_BLOCK_COLLISIONS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_CHUNK_BLOCK_READS` | `PLATFORM_FAST_CHUNK_BLOCK_READS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_LIGHTING_CHUNK_ACCESS` | `PLATFORM_FAST_LIGHTING_CHUNK_ACCESS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_PARTICLE_PHYSICS` | `PLATFORM_FAST_PARTICLE_PHYSICS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_SIMPLE_CUBE_RENDER` | `PLATFORM_FAST_SIMPLE_CUBE_RENDER` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FAST_SURFACE_PASS` | `PLATFORM_FAST_SURFACE_PASS` | `(PS2_FAST_WORLDGEN && PS2_USE_HEIGHTMAP_TERRAIN)` | #if/array-size/typedef — see header comment |
| `PS2_FB_HEIGHT` | `` | `448` | GS framebuffer size at init |
| `PS2_FB_WIDTH` | `` | `640` | GS framebuffer size at init |
| `PS2_FLOAT_BIOME_NOISE` | `PLATFORM_FLOAT_BIOME_NOISE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_CAVE_GENERATION` | `PLATFORM_FLOAT_CAVE_GENERATION` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_COLLISION_SWEEP` | `PLATFORM_FLOAT_COLLISION_SWEEP` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_ENTITY_AI_MATH` | `PLATFORM_FLOAT_ENTITY_AI_MATH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_ENTITY_CORE_MATH` | `PLATFORM_FLOAT_ENTITY_CORE_MATH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_ENTITY_DISTANCE` | `PLATFORM_FLOAT_ENTITY_DISTANCE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_EXPLOSION_MATH` | `PLATFORM_FLOAT_EXPLOSION_MATH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_FLUID_FLOW` | `PLATFORM_FLOAT_FLUID_FLOW` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_ORE_VEINS` | `PLATFORM_FLOAT_ORE_VEINS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_VECTOR_MATH` | `PLATFORM_FLOAT_VECTOR_MATH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FLOAT_VERTEX_MATH` | `PLATFORM_FLOAT_VERTEX_MATH` | `1` | #if/array-size/typedef — see header comment |
| `PS2_FORCE_FULLBRIGHT_TERRAIN` | `PLATFORM_FORCE_FULLBRIGHT_TERRAIN` | `0` | #if/array-size/typedef — see header comment |
| `PS2_FORCE_GUI_SCALE` | `PLATFORM_FORCE_GUI_SCALE` | `2` | #if/array-size/typedef — see header comment |
| `PS2_GENERATE_MAP_FEATURES` | `PLATFORM_GENERATE_MAP_FEATURES` | `1` | #if allocation of structure generators |
| `PS2_INCREMENTAL_CHUNK_GENERATION` | `PLATFORM_INCREMENTAL_CHUNK_GENERATION` | `1` | #if/array-size/typedef — see header comment |
| `PS2_INTEGER_FLOOR_DOUBLE` | `PLATFORM_INTEGER_FLOOR_DOUBLE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_LEGACY_CREATE_WORLD_PANEL_WIDTH` | `PLATFORM_LEGACY_CREATE_WORLD_PANEL_WIDTH` | `208` | #if/array-size/typedef — see header comment |
| `PS2_LEGACY_GUI_SCALE` | `PLATFORM_LEGACY_GUI_SCALE` | `2.0` | #if/array-size/typedef — see header comment |
| `PS2_LINEAR_DEPTH` | `` | `0` | #if in clip guard; required 0 with greedy |
| `PS2_MESH_CLUSTER_AXIS` | `` | `4` | cluster arrays sized by it |
| `PS2_MESH_FACE_SORT` | `PLATFORM_MESH_FACE_SORT` | `1` | #if/array-size/typedef — see header comment |
| `PS2_MESH_SORT_MAX_QUADS` | `PLATFORM_MESH_SORT_MAX_QUADS` | `4096` | static scratch bound in sorter |
| `PS2_MESH_STAGING_RESERVE_FOR_URGENT` | `PLATFORM_MESH_STAGING_RESERVE_FOR_URGENT` | `1` | #if/array-size/typedef — see header comment |
| `PS2_MESH_STAGING_SLOTS` | `PLATFORM_MESH_STAGING_SLOTS` | `4` | pool array size |
| `PS2_MESH_WAIT_FOR_PENDING_SOURCES` | `PLATFORM_MESH_WAIT_FOR_PENDING_SOURCES` | `0` | #if/array-size/typedef — see header comment |
| `PS2_MP_COMPRESSED_CHUNK_CACHE_BYTES` | `PLATFORM_MP_COMPRESSED_CHUNK_CACHE_BYTES` | `(6u * 1024u * 1024u)` | #if/array-size/typedef — see header comment |
| `PS2_MP_DEFERRED_CHUNKS` | `PLATFORM_MP_DEFERRED_CHUNKS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_MP_MAX_CHANGES_PER_CHUNK` | `PLATFORM_MP_MAX_CHANGES_PER_CHUNK` | `128u` | #if/array-size/typedef — see header comment |
| `PS2_MP_MAX_DEFERRED_CHANGES` | `PLATFORM_MP_MAX_DEFERRED_CHANGES` | `4096u` | #if/array-size/typedef — see header comment |
| `PS2_MP_MAX_DEFERRED_CHUNKS` | `PLATFORM_MP_MAX_DEFERRED_CHUNKS` | `512u` | #if/array-size/typedef — see header comment |
| `PS2_MP_MAX_VIEW_DISTANCE_RADIUS` | `` | `3` | MP cap invariant (ViewDistancePolicy) |
| `PS2_PERFORMANCE_FINE_BLOCKS` | `` | `(PS2_PERFORMANCE_VIEW_RADIUS * 16)` | #if/array-size/typedef — see header comment |
| `PS2_PERFORMANCE_VIEW_RADIUS` | `` | `2` | #if/array-size/typedef — see header comment |
| `PS2_PLAYER_UPDATE_CHUNK_RANGE_BLOCKS` | `PLATFORM_PLAYER_UPDATE_CHUNK_RANGE_BLOCKS` | `0` | #if/array-size/typedef — see header comment |
| `PS2_POPULATE_WORLDGEN_ANIMALS` | `PLATFORM_POPULATE_WORLDGEN_ANIMALS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_POPULATION_BLOCK_WRITER` | `PLATFORM_POPULATION_BLOCK_WRITER` | `1` | #if/array-size/typedef — see header comment |
| `PS2_PRECOMPUTE_INITIAL_HEIGHTMAP` | `PLATFORM_PRECOMPUTE_INITIAL_HEIGHTMAP` | `PS2_FAST_WORLDGEN` | #if/array-size/typedef — see header comment |
| `PS2_PRELOAD_RADIUS_BLOCKS` | `PLATFORM_PRELOAD_RADIUS_BLOCKS` | `32` | #if/array-size/typedef — see header comment |
| `PS2_RANDOM_TICK_PROFILE_INTERVAL` | `PLATFORM_RANDOM_TICK_PROFILE_INTERVAL` | `200`<br>`0` | #if/array-size/typedef — see header comment |
| `PS2_READ_ONLY_CHUNK_CACHE_RADIUS` | `PLATFORM_READ_ONLY_CHUNK_CACHE_RADIUS` | `2` | #if/array-size/typedef — see header comment |
| `PS2_READ_ONLY_CHUNK_UNLOAD_RADIUS` | `PLATFORM_READ_ONLY_CHUNK_UNLOAD_RADIUS` | `3` | #if/array-size/typedef — see header comment |
| `PS2_READ_ONLY_MAX_CHUNK_UNLOADS_PER_TICK` | `PLATFORM_READ_ONLY_MAX_CHUNK_UNLOADS_PER_TICK` | `4` | #if/array-size/typedef — see header comment |
| `PS2_READ_ONLY_MIN_UNUSED_TICKS_BEFORE_UNLOAD` | `PLATFORM_READ_ONLY_MIN_UNUSED_TICKS_BEFORE_UNLOAD` | `10` | #if/array-size/typedef — see header comment |
| `PS2_REUSE_RANDOM_DISPLAY_RNG` | `PLATFORM_REUSE_RANDOM_DISPLAY_RNG` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SEED_GAP_LIGHTING_ON_RELIGHT` | `PLATFORM_SEED_GAP_LIGHTING_ON_RELIGHT` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SHOW_LAGOMETER` | `PLATFORM_SHOW_LAGOMETER` | `0` | #if compile-out |
| `PS2_SIN_TABLE_BITS` | `PLATFORM_SIN_TABLE_BITS` | `6` | sine table size (bss/array) |
| `PS2_SKIP_BLOCK_SELECTION_BOX` | `PLATFORM_SKIP_BLOCK_SELECTION_BOX` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_CAMERA_FX` | `PLATFORM_SKIP_CAMERA_FX` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_CAVE_GENERATION` | `PLATFORM_SKIP_CAVE_GENERATION` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_CLOUDS` | `PLATFORM_SKIP_CLOUDS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_ENCLOSED_OPAQUE_CUBES` | `PLATFORM_SKIP_ENCLOSED_OPAQUE_CUBES` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_ENTITY_SHADOWS` | `PLATFORM_SKIP_ENTITY_SHADOWS` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_HAND_RENDER` | `PLATFORM_SKIP_HAND_RENDER` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_MOB_SPAWNING` | `PLATFORM_SKIP_MOB_SPAWNING` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_NEW_WORLD_FULL_SAVE` | `PLATFORM_SKIP_NEW_WORLD_FULL_SAVE` | `1` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_RAIN_SNOW` | `PLATFORM_SKIP_RAIN_SNOW` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_RAVINE_GENERATION` | `PLATFORM_SKIP_RAVINE_GENERATION` | `(PS2_FAST_WORLDGEN ? 1 : 0)` | #if sweep in provider |
| `PS2_SKIP_WORLD_ENTITIES` | `PLATFORM_SKIP_WORLD_ENTITIES` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SKIP_WORLD_PARTICLES` | `PLATFORM_SKIP_WORLD_PARTICLES` | `0` | #if/array-size/typedef — see header comment |
| `PS2_SUPPORT_HDD` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_TERRAIN_DENSITY_OCTAVES` | `PLATFORM_TERRAIN_DENSITY_OCTAVES` | `12` | only in vanilla generator ctor (#if'd out here) |
| `PS2_TERRAIN_MIPMAPS` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_TERRAIN_MIP_LEVELS` | `` | `2` | only via GameDefaults expression at settings init |
| `PS2_TERRAIN_MIP_LINEAR` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_TERRAIN_MIP_LOD_BIAS_K` | `` | `-56` | #if/array-size/typedef — see header comment |
| `PS2_TERRAIN_MIP_LOD_L` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_TERRAIN_MIP_MAX_LEVELS` | `` | `3` | TEX1 hardware cap (3 levels addressed) |
| `PS2_TERRAIN_SELECT_OCTAVES` | `PLATFORM_TERRAIN_SELECT_OCTAVES` | `6` | only in vanilla generator ctor (#if'd out here) |
| `PS2_TESSELLATOR_BUFFER_INTS` | `PLATFORM_TESSELLATOR_BUFFER_INTS` | `0x10000` | scratch buffer size |
| `PS2_TESSELLATOR_CONVERT_QUADS` | `PLATFORM_TESSELLATOR_CONVERT_QUADS` | `0` | #if/array-size/typedef — see header comment |
| `PS2_USE_HEIGHTMAP_TERRAIN` | `PLATFORM_USE_HEIGHTMAP_TERRAIN` | `1` | ChunkProviderGenerate member layout #if'd |
| `PS2_VERTICAL_CHUNK_COUNT` | `PLATFORM_VERTICAL_CHUNK_COUNT` | `3` | renderer grid layout |
| `PS2_VIEW_DISTANCE_DEFAULT_RADIUS` | `` | `PS2_VISIBLE_CHUNK_RADIUS` | #if/array-size/typedef — see header comment |
| `PS2_VIEW_DISTANCE_MAX_RADIUS` | `` | `6` | ladder definition (ViewDistancePolicy) |
| `PS2_VIEW_DISTANCE_MIN_RADIUS` | `` | `1` | ladder definition (ViewDistancePolicy) |
| `PS2_VISIBLE_CHUNK_DIAMETER` | `PLATFORM_VISIBLE_CHUNK_DIAMETER` | `(PS2_VISIBLE_CHUNK_RADIUS * 2 + 1)` | derived from above |
| `PS2_VISIBLE_CHUNK_RADIUS` | `PLATFORM_VISIBLE_CHUNK_RADIUS` | `2` | grid default; ladder runtime via ViewDistancePolicy |
| `PS2_VU0_CLUSTER_CULL` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_VU1_CLIPPED_PARTIALS` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_VU1_CLIPPED_PROBE_BATCHES_PER_FRAME` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_VU1_GUARD_BAND_PARTIALS` | `` | `1` | #if/array-size/typedef — see header comment |
| `PS2_VU1_SIDE_CLIPPED_PARTIALS` | `` | `0` | #if/array-size/typedef — see header comment |
| `PS2_VU1_TERRAIN_CANARY` | `` | `0` | #if/array-size/typedef — see header comment |

## d — Obsolete / duplicate / no consumption

| Macro | Alias | Default (header) | Evidencia |
|---|---|---|---|
| `PS2_DIRECT_CAMERA_DEADZONE` | `PLATFORM_DIRECT_CAMERA_DEADZONE` | `0.18f` | alias PLATFORM_DIRECT_CAMERA_DEADZONE has zero readers; canonical is Ps2AnalogFilter via controllerDeadzone |
| `PS2_DIRECT_MOVE_DEADZONE` | `PLATFORM_ANALOG_MOVE_DEADZONE` | `0.18f // legacy fallback; Ps2AnalogFilter is canonical` | alias PLATFORM_ANALOG_MOVE_DEADZONE has zero readers; canonical is Ps2AnalogFilter |
| `PS2_FOG_CULL_FRACTION` | `` | `1.0f` | defined + CMake harness option PS2_PERF_FOG_CULL, zero readers in src/ |
| `PS2_PERF_LOG_INTERVAL_FRAMES` | `` | `120` | zero readers (periodic log is hard-coded in Display_ps2) |
| `PS2_POPULATE_CLAY_VEINS` | `PLATFORM_POPULATE_CLAY_VEINS` | `(PS2_FAST_WORLDGEN ? 2 : 10)` | BiomeDecorator uses clayPerChunk member (=1), macro never read on PS2 path |
| `PS2_POPULATE_TREE_BONUS` | `PLATFORM_POPULATE_TREE_BONUS` | `(PS2_FAST_WORLDGEN ? 2 : 0)` | zero readers |
