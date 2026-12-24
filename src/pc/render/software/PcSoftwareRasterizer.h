#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include "platform/RenderAPI.h"

struct PcSoftwareVertex
{
    float x, y, z, w; // clip space
    float sx, sy, sz; // screen space (sx, sy in pixels, sz in [0, 1])
    float invW;       // 1.0f / w
    float u0, v0;     // tex coords 0
    float u1, v1;     // tex coords 1
    float r, g, b, a; // vertex color in [0.0f, 1.0f]
    float nx, ny, nz; // vertex normal
};

void pcSoftwareDrawTriangle(const PcSoftwareVertex& v0, const PcSoftwareVertex& v1, const PcSoftwareVertex& v2);
void pcSoftwareDrawLine(const PcSoftwareVertex& v0, const PcSoftwareVertex& v1);
void pcSoftwareDrawPoint(const PcSoftwareVertex& v0);

bool pcSoftwareDrawInterleaved(const RenderInterleavedMesh& mesh);

#endif
