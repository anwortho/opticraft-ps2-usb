#include "pc/render/software/PcSoftwareMatrix.h"

#if PLATFORM_PC

#include <cmath>

PcSoftwareMatrix pcSoftwareMatrixIdentity()
{
    PcSoftwareMatrix matrix{};
    matrix.values[0] = 1.0f;
    matrix.values[5] = 1.0f;
    matrix.values[10] = 1.0f;
    matrix.values[15] = 1.0f;
    return matrix;
}

PcSoftwareMatrix pcSoftwareMatrixMultiply(const PcSoftwareMatrix& left, const PcSoftwareMatrix& right)
{
    PcSoftwareMatrix result{};
    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            float value = 0.0f;
            for (int k = 0; k < 4; ++k)
                value += left.values[k * 4 + row] * right.values[column * 4 + k];
            result.values[column * 4 + row] = value;
        }
    }
    return result;
}

PcSoftwareMatrix pcSoftwareMatrixMultiplyAffine(const PcSoftwareMatrix& left, const PcSoftwareMatrix& right)
{
    PcSoftwareMatrix result{};
    for (int column = 0; column < 3; ++column)
    {
        for (int row = 0; row < 3; ++row)
        {
            result.values[column * 4 + row] =
                left.values[row] * right.values[column * 4] +
                left.values[4 + row] * right.values[column * 4 + 1] +
                left.values[8 + row] * right.values[column * 4 + 2];
        }
    }

    for (int row = 0; row < 3; ++row)
    {
        result.values[12 + row] =
            left.values[row] * right.values[12] +
            left.values[4 + row] * right.values[13] +
            left.values[8 + row] * right.values[14] +
            left.values[12 + row];
    }

    result.values[15] = 1.0f;
    return result;
}

PcSoftwareMatrix pcSoftwareMatrixTranslation(float x, float y, float z)
{
    PcSoftwareMatrix matrix = pcSoftwareMatrixIdentity();
    matrix.values[12] = x;
    matrix.values[13] = y;
    matrix.values[14] = z;
    return matrix;
}

PcSoftwareMatrix pcSoftwareMatrixScale(float x, float y, float z)
{
    PcSoftwareMatrix matrix = pcSoftwareMatrixIdentity();
    matrix.values[0] = x;
    matrix.values[5] = y;
    matrix.values[10] = z;
    return matrix;
}

PcSoftwareMatrix pcSoftwareMatrixRotation(float degrees, float x, float y, float z)
{
    const float length = std::sqrt(x * x + y * y + z * z);
    if (length <= 0.000001f)
        return pcSoftwareMatrixIdentity();

    x /= length;
    y /= length;
    z /= length;
    const float radians = degrees * 0.01745329251994329577f;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    const float oneMinusC = 1.0f - c;

    PcSoftwareMatrix matrix = pcSoftwareMatrixIdentity();
    matrix.values[0] = x * x * oneMinusC + c;
    matrix.values[4] = x * y * oneMinusC - z * s;
    matrix.values[8] = x * z * oneMinusC + y * s;

    matrix.values[1] = y * x * oneMinusC + z * s;
    matrix.values[5] = y * y * oneMinusC + c;
    matrix.values[9] = y * z * oneMinusC - x * s;

    matrix.values[2] = z * x * oneMinusC - y * s;
    matrix.values[6] = z * y * oneMinusC + x * s;
    matrix.values[10] = z * z * oneMinusC + c;
    return matrix;
}

PcSoftwareMatrix pcSoftwareMatrixFrustum(double left, double right, double bottom, double top, double nearValue, double farValue)
{
    PcSoftwareMatrix matrix{};
    matrix.values[0] = static_cast<float>((2.0 * nearValue) / (right - left));
    matrix.values[5] = static_cast<float>((2.0 * nearValue) / (top - bottom));
    matrix.values[8] = static_cast<float>((right + left) / (right - left));
    matrix.values[9] = static_cast<float>((top + bottom) / (top - bottom));
    matrix.values[10] = static_cast<float>(-(farValue + nearValue) / (farValue - nearValue));
    matrix.values[11] = -1.0f;
    matrix.values[14] = static_cast<float>(-(2.0 * farValue * nearValue) / (farValue - nearValue));
    return matrix;
}

PcSoftwareMatrix pcSoftwareMatrixOrtho(double left, double right, double bottom, double top, double nearValue, double farValue)
{
    PcSoftwareMatrix matrix = pcSoftwareMatrixIdentity();
    matrix.values[0] = static_cast<float>(2.0 / (right - left));
    matrix.values[5] = static_cast<float>(2.0 / (top - bottom));
    matrix.values[10] = static_cast<float>(-2.0 / (farValue - nearValue));
    matrix.values[12] = static_cast<float>(-(right + left) / (right - left));
    matrix.values[13] = static_cast<float>(-(top + bottom) / (top - bottom));
    matrix.values[14] = static_cast<float>(-(farValue + nearValue) / (farValue - nearValue));
    return matrix;
}

#endif
