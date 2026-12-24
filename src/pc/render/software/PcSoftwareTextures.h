#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <cstdint>
#include <vector>

struct PcSoftwareTextureRecord
{
    int width = 0;
    int height = 0;
    int maxLevel = 0;
    bool blur = false;
    bool clamp = false;
    std::vector<std::uint32_t> pixels; // 0xAARRGGBB in memory
};

void pcSoftwareGenerateTextures(int count, int* textures);
void pcSoftwareDeleteTextures(int count, const int* textures);
bool pcSoftwareTextureIsValid(int texture);
void pcSoftwareBindTexture(int unit, int texture);
int  pcSoftwareGetBoundTexture(int unit);
void pcSoftwareTextureImageRgba(int level, int width, int height, const void* pixels);
void pcSoftwareTextureSubImageRgba(int level, int x, int y, int width, int height, const void* pixels);
void pcSoftwareTextureParameters(bool blur, bool mipmaps, bool clamp);
bool pcSoftwareTextureBeginUpload(int texture, int width, int height, int maxLevel,
                                  bool blur, bool clamp, bool tileAtlas, bool highPrecision);
void pcSoftwareResetTextures();
PcSoftwareTextureRecord* pcSoftwareGetTextureRecord(int texture);

// Shared sampler used by the rasterizer and the legacy sample helper. Honours
// rec->blur (bilinear) as well as clamp/wrap addressing.
std::uint32_t pcSoftwareSampleTexelRgba(const PcSoftwareTextureRecord& rec, float u, float v);

void pcSoftwareSampleTexture(int unit, float u, float v, float& r, float& g, float& b, float& a);

#endif
