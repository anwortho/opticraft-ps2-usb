#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <array>
#include <cstdint>
#include <vector>

#include "pc/render/software/PcSoftwareMatrix.h"
#include "platform/RenderAPI.h"

struct PcSoftwareMatrixStack
{
    std::vector<PcSoftwareMatrix> values{pcSoftwareMatrixIdentity()};

    PcSoftwareMatrix& top() { return values.back(); }
    const PcSoftwareMatrix& top() const { return values.back(); }
};

struct PcSoftwareState
{
    int activeTextureUnit = 0;
    int clientTextureUnit = 0;
    std::array<bool, 2> textureEnabled{{false, false}};
    std::array<std::array<float, 2>, 2> currentTexCoord{{{{0.0f, 0.0f}}, {{0.0f, 0.0f}}}};

    RenderMatrixMode matrixMode = RenderMatrixMode::ModelView;
    PcSoftwareMatrixStack modelView;
    PcSoftwareMatrixStack projection;
    std::array<PcSoftwareMatrixStack, 2> textureMatrices;

    std::array<float, 4> currentColor{{1.0f, 1.0f, 1.0f, 1.0f}};
    std::array<float, 3> currentNormal{{0.0f, 1.0f, 0.0f}};
    std::array<float, 4> clearColor{{0.0f, 0.0f, 0.0f, 0.0f}};
    double clearDepth = 1.0;
    std::array<int, 4> viewport{{0, 0, 854, 480}};

    bool depthTestEnabled = false;
    bool depthMaskEnabled = true;
    RenderCompare depthFunc = RenderCompare::LessEqual;

    bool blendEnabled = false;
    RenderBlendFactor blendSrc = RenderBlendFactor::SrcAlpha;
    RenderBlendFactor blendDst = RenderBlendFactor::OneMinusSrcAlpha;

    bool alphaTestEnabled = false;
    RenderCompare alphaFunc = RenderCompare::Greater;
    float alphaRef = 0.1f;

    bool cullEnabled = false;
    RenderFace cullFace = RenderFace::Back;

    bool lightingEnabled = false;
    bool colorMaterialEnabled = false;
    std::array<float, 4> ambientLight{{0.2f, 0.2f, 0.2f, 1.0f}};
    std::array<float, 4> light0Dir{{0.0f, 1.0f, 0.0f, 0.0f}};
    std::array<float, 4> light0Diffuse{{0.8f, 0.8f, 0.8f, 1.0f}};
    bool light0Enabled = false;

    bool fogEnabled = false;
    RenderFogMode fogMode = RenderFogMode::Linear;
    float fogStart = 0.0f;
    float fogEnd = 1.0f;
    float fogDensity = 1.0f;
    std::array<float, 4> fogColor{{0.0f, 0.0f, 0.0f, 0.0f}};

    bool polygonOffsetEnabled = false;
    float polygonOffsetFactor = 0.0f;
    float polygonOffsetUnits = 0.0f;
    float lineWidth = 1.0f;

    bool colorMaskR = true;
    bool colorMaskG = true;
    bool colorMaskB = true;
    bool colorMaskA = true;

    RenderShadeModel shadeModel = RenderShadeModel::Smooth;

    // Occlusion query state
    int activeOcclusionQuery = 0;
    unsigned int occlusionSamples = 0;

    bool mvpDirty = true;
    PcSoftwareMatrix cachedMvp = pcSoftwareMatrixIdentity();
};

PcSoftwareState& pcSoftwareState();
const PcSoftwareMatrix& pcSoftwareGetMvp();
void pcSoftwareMarkMvpDirty();

#endif
