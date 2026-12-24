#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <array>

struct PcSoftwareMatrix
{
    std::array<float, 16> values{};
};

PcSoftwareMatrix pcSoftwareMatrixIdentity();
PcSoftwareMatrix pcSoftwareMatrixMultiply(const PcSoftwareMatrix& left, const PcSoftwareMatrix& right);
PcSoftwareMatrix pcSoftwareMatrixMultiplyAffine(const PcSoftwareMatrix& left, const PcSoftwareMatrix& right);
PcSoftwareMatrix pcSoftwareMatrixTranslation(float x, float y, float z);
PcSoftwareMatrix pcSoftwareMatrixScale(float x, float y, float z);
PcSoftwareMatrix pcSoftwareMatrixRotation(float degrees, float x, float y, float z);
PcSoftwareMatrix pcSoftwareMatrixFrustum(double left, double right, double bottom, double top, double nearValue, double farValue);
PcSoftwareMatrix pcSoftwareMatrixOrtho(double left, double right, double bottom, double top, double nearValue, double farValue);

inline void pcSoftwareTransformVec4(const PcSoftwareMatrix& m,
                                    float x, float y, float z, float w,
                                    float& ox, float& oy, float& oz, float& ow)
{
    ox = m.values[0] * x + m.values[4] * y + m.values[8] * z + m.values[12] * w;
    oy = m.values[1] * x + m.values[5] * y + m.values[9] * z + m.values[13] * w;
    oz = m.values[2] * x + m.values[6] * y + m.values[10] * z + m.values[14] * w;
    ow = m.values[3] * x + m.values[7] * y + m.values[11] * z + m.values[15] * w;
}

inline void pcSoftwareTransformNormal(const PcSoftwareMatrix& m,
                                      float x, float y, float z,
                                      float& ox, float& oy, float& oz)
{
    ox = m.values[0] * x + m.values[4] * y + m.values[8] * z;
    oy = m.values[1] * x + m.values[5] * y + m.values[9] * z;
    oz = m.values[2] * x + m.values[6] * y + m.values[10] * z;
}

#endif
