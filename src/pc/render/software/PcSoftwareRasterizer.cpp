#include "pc/render/software/PcSoftwareRasterizer.h"

#if PLATFORM_PC

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#include "pc/render/software/PcSoftwareContext.h"
#include "pc/render/software/PcSoftwareInternal.h"
#include "pc/render/software/PcSoftwareTextures.h"

namespace
{

inline bool depthPass(RenderCompare func, float z, float depthBuf)
{
    switch (func)
    {
    case RenderCompare::Never: return false;
    case RenderCompare::Less: return z < depthBuf;
    case RenderCompare::Equal: return std::abs(z - depthBuf) < 0.0001f;
    case RenderCompare::LessEqual: return z <= depthBuf;
    case RenderCompare::Greater: return z > depthBuf;
    case RenderCompare::NotEqual: return std::abs(z - depthBuf) >= 0.0001f;
    case RenderCompare::GreaterEqual: return z >= depthBuf;
    case RenderCompare::Always: return true;
    }
    return true;
}

inline bool alphaPass(RenderCompare func, float a, float ref)
{
    switch (func)
    {
    case RenderCompare::Never: return false;
    case RenderCompare::Less: return a < ref;
    case RenderCompare::Equal: return std::abs(a - ref) < 0.01f;
    case RenderCompare::LessEqual: return a <= ref;
    case RenderCompare::Greater: return a > ref;
    case RenderCompare::NotEqual: return std::abs(a - ref) >= 0.01f;
    case RenderCompare::GreaterEqual: return a >= ref;
    case RenderCompare::Always: return true;
    }
    return true;
}

inline void getBlendFactor(RenderBlendFactor factor,
                           float sr, float sg, float sb, float sa,
                           float dr, float dg, float db, float da,
                           float& fr, float& fg, float& fb, float& fa)
{
    switch (factor)
    {
    case RenderBlendFactor::Zero: fr = fg = fb = fa = 0.0f; break;
    case RenderBlendFactor::One: fr = fg = fb = fa = 1.0f; break;
    case RenderBlendFactor::SrcColor: fr = sr; fg = sg; fb = sb; fa = sa; break;
    case RenderBlendFactor::OneMinusSrcColor: fr = 1.0f - sr; fg = 1.0f - sg; fb = 1.0f - sb; fa = 1.0f - sa; break;
    case RenderBlendFactor::SrcAlpha: fr = fg = fb = fa = sa; break;
    case RenderBlendFactor::OneMinusSrcAlpha: fr = fg = fb = fa = 1.0f - sa; break;
    case RenderBlendFactor::DstAlpha: fr = fg = fb = fa = da; break;
    case RenderBlendFactor::OneMinusDstAlpha: fr = fg = fb = fa = 1.0f - da; break;
    case RenderBlendFactor::DstColor: fr = dr; fg = dg; fb = db; fa = da; break;
    case RenderBlendFactor::OneMinusDstColor: fr = 1.0f - dr; fg = 1.0f - dg; fb = 1.0f - db; fa = 1.0f - da; break;
    }
}

inline void blendPixels(RenderBlendFactor srcF, RenderBlendFactor dstF,
                        float sr, float sg, float sb, float sa,
                        float dr, float dg, float db, float da,
                        float& or_, float& og, float& ob, float& oa)
{
    float sFr, sFg, sFb, sFa;
    float dFr, dFg, dFb, dFa;
    getBlendFactor(srcF, sr, sg, sb, sa, dr, dg, db, da, sFr, sFg, sFb, sFa);
    getBlendFactor(dstF, sr, sg, sb, sa, dr, dg, db, da, dFr, dFg, dFb, dFa);
    or_ = std::clamp(sr * sFr + dr * dFr, 0.0f, 1.0f);
    og = std::clamp(sg * sFg + dg * dFg, 0.0f, 1.0f);
    ob = std::clamp(sb * sFb + db * dFb, 0.0f, 1.0f);
    oa = std::clamp(sa * sFa + da * dFa, 0.0f, 1.0f);
}

inline void applyFog(const PcSoftwareState& s, float z, float& r, float& g, float& b)
{
    if (!s.fogEnabled)
        return;

    float f = 1.0f;
    if (s.fogMode == RenderFogMode::Exp)
    {
        f = std::exp(-s.fogDensity * z);
    }
    else if (s.fogMode == RenderFogMode::Exp2)
    {
        const float d = s.fogDensity * z;
        f = std::exp(-d * d);
    }
    else
    {
        if (s.fogEnd > s.fogStart)
            f = (s.fogEnd - z) / (s.fogEnd - s.fogStart);
    }
    f = std::clamp(f, 0.0f, 1.0f);
    r = f * r + (1.0f - f) * s.fogColor[0];
    g = f * g + (1.0f - f) * s.fogColor[1];
    b = f * b + (1.0f - f) * s.fogColor[2];
}

inline void mapToScreen(PcSoftwareVertex& v, int vpX, int vpY, int vpW, int vpH)
{
    v.invW = 1.0f / v.w;
    const float ndcX = v.x * v.invW;
    const float ndcY = v.y * v.invW;
    const float ndcZ = v.z * v.invW;
    v.sx = vpX + (ndcX + 1.0f) * 0.5f * vpW;
    v.sy = vpY + (ndcY + 1.0f) * 0.5f * vpH;
    v.sz = std::clamp((ndcZ + 1.0f) * 0.5f, 0.0f, 1.0f);
}

inline PcSoftwareVertex lerpVertex(const PcSoftwareVertex& a, const PcSoftwareVertex& b, float t)
{
    PcSoftwareVertex res;
    res.x = a.x + t * (b.x - a.x);
    res.y = a.y + t * (b.y - a.y);
    res.z = a.z + t * (b.z - a.z);
    res.w = a.w + t * (b.w - a.w);
    res.invW = (res.w != 0.0f) ? (1.0f / res.w) : 1.0f;
    res.sx = a.sx + t * (b.sx - a.sx);
    res.sy = a.sy + t * (b.sy - a.sy);
    res.sz = a.sz + t * (b.sz - a.sz);
    res.u0 = a.u0 + t * (b.u0 - a.u0);
    res.v0 = a.v0 + t * (b.v0 - a.v0);
    res.u1 = a.u1 + t * (b.u1 - a.u1);
    res.v1 = a.v1 + t * (b.v1 - a.v1);
    res.r = a.r + t * (b.r - a.r);
    res.g = a.g + t * (b.g - a.g);
    res.b = a.b + t * (b.b - a.b);
    res.a = a.a + t * (b.a - a.a);
    res.nx = a.nx + t * (b.nx - a.nx);
    res.ny = a.ny + t * (b.ny - a.ny);
    res.nz = a.nz + t * (b.nz - a.nz);
    return res;
}

inline void applyTextureMatrix(const PcSoftwareMatrix& matrix, float& u, float& v)
{
    float ou = 0.0f, ov = 0.0f, oz = 0.0f, ow = 0.0f;
    pcSoftwareTransformVec4(matrix, u, v, 0.0f, 1.0f, ou, ov, oz, ow);
    if (ow != 0.0f && ow != 1.0f)
    {
        ou /= ow;
        ov /= ow;
    }
    u = ou;
    v = ov;
}

inline std::uint32_t sampleTexel(const PcSoftwareTextureRecord* rec, float u, float v)
{
    return pcSoftwareSampleTexelRgba(*rec, u, v);
}

inline void applyFogLinear(float inverseRange, float fogEnd,
                           float fogR, float fogG, float fogB,
                           float depth, float& r, float& g, float& b)
{
    const float f = std::clamp((fogEnd - depth) * inverseRange, 0.0f, 1.0f);
    const float invF = 1.0f - f;
    r = f * r + invF * fogR;
    g = f * g + invF * fogG;
    b = f * b + invF * fogB;
}

}

void pcSoftwareDrawTriangle(const PcSoftwareVertex& v0, const PcSoftwareVertex& v1, const PcSoftwareVertex& v2)
{
    const auto& state = pcSoftwareState();
    auto& colorBuf = pcSoftwareColorBuffer();
    auto& depthBuf = pcSoftwareDepthBuffer();
    const int fbW = pcSoftwareBufferWidth();
    const int fbH = pcSoftwareBufferHeight();

    if (colorBuf.empty() || depthBuf.empty() || fbW <= 0 || fbH <= 0)
        return;

    // Signed triangle 2D area. The frame buffer is stored in GL row order
    // (row 0 at the bottom) and mapToScreen() produces GL window coordinates,
    // so positive area is the default GL front face (CCW). Keep the signed
    // value: barycentric weights rely on its sign for both windings.
    const float area = (v1.sx - v0.sx) * (v2.sy - v0.sy) - (v1.sy - v0.sy) * (v2.sx - v0.sx);

    if (state.cullEnabled)
    {
        const bool frontFacing = (area > 0.0f);
        if (state.cullFace == RenderFace::FrontAndBack ||
            (state.cullFace == RenderFace::Back && !frontFacing) ||
            (state.cullFace == RenderFace::Front && frontFacing))
            return;
    }

    if (std::abs(area) < 0.00001f)
        return;

    const float invArea = 1.0f / area;

    // Top-left fill rule. GL rasterizes quads as two triangles; without a
    // deterministic tie-break the shared diagonal is written by both triangles
    // (or by neither). With negative edge tolerance it was written twice, which
    // double-blends translucent GUI borders and leaves visible diagonal seams.
    // For each edge opposite vertex i, include pixels lying exactly on it only
    // when it is the top or left edge of this triangle.
    const float orientation = (area > 0.0f) ? 1.0f : -1.0f;
    const PcSoftwareVertex* const tri[3] = {&v0, &v1, &v2};
    std::array<bool, 3> inclusiveEdge{};
    for (int i = 0; i < 3; ++i)
    {
        const int j = (i + 1) % 3;
        const int k = (i + 2) % 3;
        const float ex = tri[k]->sx - tri[j]->sx;
        const float ey = tri[k]->sy - tri[j]->sy;
        if (ey == 0.0f)
            inclusiveEdge[i] = (orientation * ex) < 0.0f;
        else
            inclusiveEdge[i] = (orientation * ey) < 0.0f;
    }

    // Clamped screen bounding box. The viewport can be larger than the capped
    // frame buffer during a resize, so intersect it explicitly.
    const int viewportMinX = std::max(0, state.viewport[0]);
    const int viewportMinY = std::max(0, state.viewport[1]);
    const int viewportMaxX = std::min(fbW, state.viewport[0] + state.viewport[2]);
    const int viewportMaxY = std::min(fbH, state.viewport[1] + state.viewport[3]);

    const int minX = std::max(viewportMinX, static_cast<int>(std::floor(std::min({v0.sx, v1.sx, v2.sx}))));
    const int maxX = std::min(viewportMaxX - 1, static_cast<int>(std::ceil(std::max({v0.sx, v1.sx, v2.sx}))));
    const int minY = std::max(viewportMinY, static_cast<int>(std::floor(std::min({v0.sy, v1.sy, v2.sy}))));
    const int maxY = std::min(viewportMaxY - 1, static_cast<int>(std::ceil(std::max({v0.sy, v1.sy, v2.sy}))));

    if (minX > maxX || minY > maxY)
        return;

    const float dw0_dx = (v1.sy - v2.sy) * invArea;
    const float dw0_dy = (v2.sx - v1.sx) * invArea;
    const float dw1_dx = (v2.sy - v0.sy) * invArea;
    const float dw1_dy = (v0.sx - v2.sx) * invArea;
    const float dw2_dx = (v0.sy - v1.sy) * invArea;
    const float dw2_dy = (v1.sx - v0.sx) * invArea;

    const float startX = minX + 0.5f;
    const float startY = minY + 0.5f;

    float rowW0 = ((startX - v1.sx) * (v1.sy - v2.sy) - (startY - v1.sy) * (v1.sx - v2.sx)) * invArea;
    float rowW1 = ((startX - v2.sx) * (v2.sy - v0.sy) - (startY - v2.sy) * (v2.sx - v0.sx)) * invArea;
    float rowW2 = ((startX - v0.sx) * (v0.sy - v1.sy) - (startY - v0.sy) * (v0.sx - v1.sx)) * invArea;

    // Pre-multiply perspective-correct attributes by invW once, then advance
    // them with the same barycentric gradients as the edge functions. This is
    // the single biggest rasterizer win: the hot loop only needs additions
    // instead of three multiplies and two adds per attribute per pixel.
    const float invW0 = v0.invW, invW1 = v1.invW, invW2 = v2.invW;
    const float pR_0 = v0.r * invW0, pR_1 = v1.r * invW1, pR_2 = v2.r * invW2;
    const float pG_0 = v0.g * invW0, pG_1 = v1.g * invW1, pG_2 = v2.g * invW2;
    const float pB_0 = v0.b * invW0, pB_1 = v1.b * invW1, pB_2 = v2.b * invW2;
    const float pA_0 = v0.a * invW0, pA_1 = v1.a * invW1, pA_2 = v2.a * invW2;

    const float pU0_0 = v0.u0 * invW0, pU0_1 = v1.u0 * invW1, pU0_2 = v2.u0 * invW2;
    const float pV0_0 = v0.v0 * invW0, pV0_1 = v1.v0 * invW1, pV0_2 = v2.v0 * invW2;
    const float pU1_0 = v0.u1 * invW0, pU1_1 = v1.u1 * invW1, pU1_2 = v2.u1 * invW2;
    const float pV1_0 = v0.v1 * invW0, pV1_1 = v1.v1 * invW1, pV1_2 = v2.v1 * invW2;

    const auto startValue = [&](float a, float b, float c) {
        return rowW0 * a + rowW1 * b + rowW2 * c;
    };
    const auto xStep = [&](float a, float b, float c) {
        return dw0_dx * a + dw1_dx * b + dw2_dx * c;
    };

    float rowInvW = startValue(invW0, invW1, invW2);
    float rowSz = startValue(v0.sz, v1.sz, v2.sz);
    float rowR = startValue(pR_0, pR_1, pR_2);
    float rowG = startValue(pG_0, pG_1, pG_2);
    float rowB = startValue(pB_0, pB_1, pB_2);
    float rowA = startValue(pA_0, pA_1, pA_2);
    float rowU0 = startValue(pU0_0, pU0_1, pU0_2);
    float rowV0 = startValue(pV0_0, pV0_1, pV0_2);
    float rowU1 = startValue(pU1_0, pU1_1, pU1_2);
    float rowV1 = startValue(pV1_0, pV1_1, pV1_2);

    const float dInvW = xStep(invW0, invW1, invW2);
    const float dSz = xStep(v0.sz, v1.sz, v2.sz);
    const float dR = xStep(pR_0, pR_1, pR_2);
    const float dG = xStep(pG_0, pG_1, pG_2);
    const float dB = xStep(pB_0, pB_1, pB_2);
    const float dA = xStep(pA_0, pA_1, pA_2);
    const float dU0 = xStep(pU0_0, pU0_1, pU0_2);
    const float dV0 = xStep(pV0_0, pV0_1, pV0_2);
    const float dU1 = xStep(pU1_0, pU1_1, pU1_2);
    const float dV1 = xStep(pV1_0, pV1_1, pV1_2);

    const auto yStep = [&](float a, float b, float c) {
        return dw0_dy * a + dw1_dy * b + dw2_dy * c;
    };
    const float dyInvW = yStep(invW0, invW1, invW2);
    const float dySz = yStep(v0.sz, v1.sz, v2.sz);
    const float dyR = yStep(pR_0, pR_1, pR_2);
    const float dyG = yStep(pG_0, pG_1, pG_2);
    const float dyB = yStep(pB_0, pB_1, pB_2);
    const float dyA = yStep(pA_0, pA_1, pA_2);
    const float dyU0 = yStep(pU0_0, pU0_1, pU0_2);
    const float dyV0 = yStep(pV0_0, pV0_1, pV0_2);
    const float dyU1 = yStep(pU1_0, pU1_1, pU1_2);
    const float dyV1 = yStep(pV1_0, pV1_1, pV1_2);

    // Cache texture parameters once per triangle
    const PcSoftwareTextureRecord* texRec0 = nullptr;
    if (state.textureEnabled[0])
    {
        texRec0 = pcSoftwareGetTextureRecord(pcSoftwareGetBoundTexture(0));
        if (texRec0 != nullptr && (texRec0->pixels.empty() || texRec0->width <= 0 || texRec0->height <= 0))
            texRec0 = nullptr;
    }

    const PcSoftwareTextureRecord* texRec1 = nullptr;
    if (state.textureEnabled[1])
    {
        texRec1 = pcSoftwareGetTextureRecord(pcSoftwareGetBoundTexture(1));
        if (texRec1 != nullptr && (texRec1->pixels.empty() || texRec1->width <= 0 || texRec1->height <= 0))
            texRec1 = nullptr;
    }

    const bool depthTest = state.depthTestEnabled;
    const RenderCompare depthFunc = state.depthFunc;
    const bool fastDepthLessEqual = depthFunc == RenderCompare::LessEqual;
    const bool depthMask = state.depthMaskEnabled;
    const bool alphaTest = state.alphaTestEnabled;
    const RenderCompare alphaFunc = state.alphaFunc;
    const bool fastAlphaGreater = alphaFunc == RenderCompare::Greater;
    const float alphaRef = state.alphaRef;
    const bool blend = state.blendEnabled;
    const RenderBlendFactor blendSrc = state.blendSrc;
    const RenderBlendFactor blendDst = state.blendDst;
    const bool standardAlphaBlend = (blend && blendSrc == RenderBlendFactor::SrcAlpha &&
                                     blendDst == RenderBlendFactor::OneMinusSrcAlpha);
    const bool fog = state.fogEnabled;
    const bool linearFog = fog && state.fogMode == RenderFogMode::Linear;
    const float fogInvRange = (state.fogEnd > state.fogStart)
        ? 1.0f / (state.fogEnd - state.fogStart) : 0.0f;
    const float fogR = state.fogColor[0];
    const float fogG = state.fogColor[1];
    const float fogB = state.fogColor[2];
    const float polygonOffset = state.polygonOffsetEnabled ? state.polygonOffsetUnits * 0.00005f : 0.0f;
    const bool maskR = state.colorMaskR;
    const bool maskG = state.colorMaskG;
    const bool maskB = state.colorMaskB;
    const bool maskA = state.colorMaskA;
    const bool updateOcclusion = state.activeOcclusionQuery > 0;
    auto& occlusionSamples = pcSoftwareState().occlusionSamples;
    constexpr float edgeEpsilon = 0.000001f;
    constexpr float inv255 = 1.0f / 255.0f;

    const auto toByte = [](float value) -> std::uint32_t {
        return static_cast<std::uint32_t>(std::clamp(value * 255.0f, 0.0f, 255.0f));
    };

    const auto storePixel = [&](std::size_t idx, float sz,
                                std::uint32_t ur, std::uint32_t ug,
                                std::uint32_t ub, std::uint32_t ua)
    {
        const std::uint32_t dst = colorBuf[idx];
        colorBuf[idx] = ((maskA ? ua : (dst >> 24) & 0xFF) << 24) |
                        ((maskR ? ur : (dst >> 16) & 0xFF) << 16) |
                        ((maskG ? ug : (dst >> 8) & 0xFF) << 8) |
                         (maskB ? ub : (dst & 0xFF));
        if (depthMask)
            depthBuf[idx] = sz;
        if (updateOcclusion)
            ++occlusionSamples;
    };

    for (int y = minY; y <= maxY; ++y)
    {
        float curW0 = rowW0, curW1 = rowW1, curW2 = rowW2;
        float curInvW = rowInvW, curSz = rowSz;
        float curR = rowR, curG = rowG, curB = rowB, curA = rowA;
        float curU0 = rowU0, curV0 = rowV0, curU1 = rowU1, curV1 = rowV1;
        const std::size_t rowOffset = static_cast<std::size_t>(y) * fbW;

        for (int x = minX; x <= maxX; ++x)
        {
            const bool inside =
                (curW0 > edgeEpsilon || (curW0 >= -edgeEpsilon && inclusiveEdge[0])) &&
                (curW1 > edgeEpsilon || (curW1 >= -edgeEpsilon && inclusiveEdge[1])) &&
                (curW2 > edgeEpsilon || (curW2 >= -edgeEpsilon && inclusiveEdge[2]));
            if (inside)
            {
                const std::size_t idx = rowOffset + x;
                float sz = std::clamp(curSz + polygonOffset, 0.0f, 1.0f);

                if (!depthTest || (fastDepthLessEqual
                        ? sz <= depthBuf[idx]
                        : depthPass(depthFunc, sz, depthBuf[idx])))
                {
                    // All attributes were pre-multiplied by 1/w and are
                    // advanced incrementally; only the final division remains.
                    const float w = (curInvW != 0.0f) ? (1.0f / curInvW) : 1.0f;
                    float r = curR * w;
                    float g = curG * w;
                    float b = curB * w;
                    float a = curA * w;

                    if (texRec0 != nullptr)
                    {
                        const std::uint32_t val = sampleTexel(texRec0, curU0 * w, curV0 * w);
                        r *= static_cast<float>((val >> 16) & 0xFF) * inv255;
                        g *= static_cast<float>((val >> 8) & 0xFF) * inv255;
                        b *= static_cast<float>(val & 0xFF) * inv255;
                        a *= static_cast<float>((val >> 24) & 0xFF) * inv255;
                    }

                    if (texRec1 != nullptr)
                    {
                        const std::uint32_t val = sampleTexel(texRec1, curU1 * w, curV1 * w);
                        r *= static_cast<float>((val >> 16) & 0xFF) * inv255;
                        g *= static_cast<float>((val >> 8) & 0xFF) * inv255;
                        b *= static_cast<float>(val & 0xFF) * inv255;
                    }

                    const bool visible = !alphaTest ||
                        (fastAlphaGreater ? a > alphaRef : alphaPass(alphaFunc, a, alphaRef));
                    if (visible)
                    {
                        if (linearFog)
                            applyFogLinear(fogInvRange, state.fogEnd, fogR, fogG, fogB, w, r, g, b);
                        else if (fog)
                            applyFog(state, w, r, g, b);

                        std::uint32_t ur = toByte(r);
                        std::uint32_t ug = toByte(g);
                        std::uint32_t ub = toByte(b);
                        std::uint32_t ua = toByte(a);

                        if (blend)
                        {
                            if (standardAlphaBlend)
                            {
                                if (ua != 0)
                                {
                                    if (ua < 255)
                                    {
                                        const std::uint32_t dstVal = colorBuf[idx];
                                        const std::uint32_t invA = 255 - ua;
                                        ur = (ur * ua + ((dstVal >> 16) & 0xFF) * invA) / 255;
                                        ug = (ug * ua + ((dstVal >> 8) & 0xFF) * invA) / 255;
                                        ub = (ub * ua + (dstVal & 0xFF) * invA) / 255;
                                        ua = 255;
                                    }
                                    storePixel(idx, sz, ur, ug, ub, ua);
                                }
                            }
                            else
                            {
                                const std::uint32_t dstVal = colorBuf[idx];
                                const float dr = static_cast<float>((dstVal >> 16) & 0xFF) * inv255;
                                const float dg = static_cast<float>((dstVal >> 8) & 0xFF) * inv255;
                                const float db = static_cast<float>(dstVal & 0xFF) * inv255;
                                const float da = static_cast<float>((dstVal >> 24) & 0xFF) * inv255;

                                float fr, fg, fb, fa;
                                blendPixels(blendSrc, blendDst, r, g, b, a, dr, dg, db, da, fr, fg, fb, fa);
                                storePixel(idx, sz, toByte(fr), toByte(fg), toByte(fb), toByte(fa));
                            }
                        }
                        else
                        {
                            storePixel(idx, sz, ur, ug, ub, ua);
                        }
                    }
                }
            }

            curW0 += dw0_dx;
            curW1 += dw1_dx;
            curW2 += dw2_dx;
            curInvW += dInvW;
            curSz += dSz;
            curR += dR;
            curG += dG;
            curB += dB;
            curA += dA;
            curU0 += dU0;
            curV0 += dV0;
            curU1 += dU1;
            curV1 += dV1;
        }

        rowW0 += dw0_dy;
        rowW1 += dw1_dy;
        rowW2 += dw2_dy;
        rowInvW += dyInvW;
        rowSz += dySz;
        rowR += dyR;
        rowG += dyG;
        rowB += dyB;
        rowA += dyA;
        rowU0 += dyU0;
        rowV0 += dyV0;
        rowU1 += dyU1;
        rowV1 += dyV1;
    }
}

void pcSoftwareDrawLine(const PcSoftwareVertex& v0, const PcSoftwareVertex& v1)
{
    const auto& state = pcSoftwareState();
    auto& colorBuf = pcSoftwareColorBuffer();
    auto& depthBuf = pcSoftwareDepthBuffer();
    const int fbW = pcSoftwareBufferWidth();
    const int fbH = pcSoftwareBufferHeight();

    if (colorBuf.empty() || depthBuf.empty() || fbW <= 0 || fbH <= 0)
        return;

    int x0 = static_cast<int>(std::round(v0.sx));
    int y0 = static_cast<int>(std::round(v0.sy));
    int x1 = static_cast<int>(std::round(v1.sx));
    int y1 = static_cast<int>(std::round(v1.sy));

    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    const float totalSteps = std::max(1, std::max(dx, dy));
    float step = 0.0f;

    const std::uint32_t color = (static_cast<std::uint32_t>(std::clamp(v0.a * 255.0f, 0.0f, 255.0f)) << 24) |
                                (static_cast<std::uint32_t>(std::clamp(v0.r * 255.0f, 0.0f, 255.0f)) << 16) |
                                (static_cast<std::uint32_t>(std::clamp(v0.g * 255.0f, 0.0f, 255.0f)) << 8) |
                                static_cast<std::uint32_t>(std::clamp(v0.b * 255.0f, 0.0f, 255.0f));

    while (true)
    {
        if (x0 >= state.viewport[0] && x0 < state.viewport[0] + state.viewport[2] &&
            y0 >= state.viewport[1] && y0 < state.viewport[1] + state.viewport[3] &&
            x0 >= 0 && x0 < fbW && y0 >= 0 && y0 < fbH)
        {
            const float t = step / totalSteps;
            const float z = v0.sz + t * (v1.sz - v0.sz);
            const std::size_t idx = static_cast<std::size_t>(y0) * fbW + x0;
            if (!state.depthTestEnabled || depthPass(state.depthFunc, z, depthBuf[idx]))
            {
                colorBuf[idx] = color;
                if (state.depthMaskEnabled)
                    depthBuf[idx] = z;
            }
        }

        if (x0 == x1 && y0 == y1)
            break;

        int e2 = 2 * err;
        if (e2 > -dy)
        {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx)
        {
            err += dx;
            y0 += sy;
        }
        step += 1.0f;
    }
}

void pcSoftwareDrawPoint(const PcSoftwareVertex& v0)
{
    const auto& state = pcSoftwareState();
    auto& colorBuf = pcSoftwareColorBuffer();
    auto& depthBuf = pcSoftwareDepthBuffer();
    const int fbW = pcSoftwareBufferWidth();
    const int fbH = pcSoftwareBufferHeight();

    const int x = static_cast<int>(std::round(v0.sx));
    const int y = static_cast<int>(std::round(v0.sy));

    if (x >= state.viewport[0] && x < state.viewport[0] + state.viewport[2] &&
        y >= state.viewport[1] && y < state.viewport[1] + state.viewport[3] &&
        x >= 0 && x < fbW && y >= 0 && y < fbH)
    {
        const std::size_t idx = static_cast<std::size_t>(y) * fbW + x;
        if (!state.depthTestEnabled || depthPass(state.depthFunc, v0.sz, depthBuf[idx]))
        {
            colorBuf[idx] = (static_cast<std::uint32_t>(std::clamp(v0.a * 255.0f, 0.0f, 255.0f)) << 24) |
                            (static_cast<std::uint32_t>(std::clamp(v0.r * 255.0f, 0.0f, 255.0f)) << 16) |
                            (static_cast<std::uint32_t>(std::clamp(v0.g * 255.0f, 0.0f, 255.0f)) << 8) |
                            static_cast<std::uint32_t>(std::clamp(v0.b * 255.0f, 0.0f, 255.0f));
            if (state.depthMaskEnabled)
                depthBuf[idx] = v0.sz;
        }
    }
}

constexpr float kClipW = 0.0001f;

using ClipDistanceFn = float (*)(const PcSoftwareVertex&);

float clipDistanceW(const PcSoftwareVertex& v)
{
    return v.w - kClipW;
}

float clipDistanceNear(const PcSoftwareVertex& v)
{
    return v.z + v.w;
}

float clipDistanceFar(const PcSoftwareVertex& v)
{
    return v.w - v.z;
}

int clipPolygon(const PcSoftwareVertex* input, int count, ClipDistanceFn distance,
                PcSoftwareVertex* output)
{
    int outputCount = 0;
    for (int i = 0; i < count; ++i)
    {
        const PcSoftwareVertex& a = input[i];
        const PcSoftwareVertex& b = input[(i + 1) % count];
        const float da = distance(a);
        const float db = distance(b);
        const bool inA = da >= 0.0f;
        const bool inB = db >= 0.0f;

        if (inA)
            output[outputCount++] = a;
        if (inA != inB)
            output[outputCount++] = lerpVertex(a, b, da / (da - db));
    }
    return outputCount;
}

bool clipLinePlane(PcSoftwareVertex& a, PcSoftwareVertex& b, ClipDistanceFn distance)
{
    const float da = distance(a);
    const float db = distance(b);
    const bool inA = da >= 0.0f;
    const bool inB = db >= 0.0f;
    if (!inA && !inB)
        return false;
    if (inA && inB)
        return true;

    const float t = da / (da - db);
    const PcSoftwareVertex intersection = lerpVertex(a, b, t);
    if (inA)
        b = intersection;
    else
        a = intersection;
    return true;
}

bool clipLine(PcSoftwareVertex& a, PcSoftwareVertex& b)
{
    return clipLinePlane(a, b, clipDistanceW) &&
           clipLinePlane(a, b, clipDistanceNear) &&
           clipLinePlane(a, b, clipDistanceFar);
}

bool vertexIsVisible(const PcSoftwareVertex& v)
{
    return v.w >= kClipW && clipDistanceNear(v) >= 0.0f && clipDistanceFar(v) >= 0.0f;
}

static void clipAndDrawTriangle(PcSoftwareVertex v0, PcSoftwareVertex v1, PcSoftwareVertex v2)
{
    const auto& s = pcSoftwareState();
    const int vpX = s.viewport[0];
    const int vpY = s.viewport[1];
    const int vpW = s.viewport[2];
    const int vpH = s.viewport[3];

    // Fast path for the overwhelming majority of terrain triangles.
    if (vertexIsVisible(v0) && vertexIsVisible(v1) && vertexIsVisible(v2))
    {
        mapToScreen(v0, vpX, vpY, vpW, vpH);
        mapToScreen(v1, vpX, vpY, vpW, vpH);
        mapToScreen(v2, vpX, vpY, vpW, vpH);
        pcSoftwareDrawTriangle(v0, v1, v2);
        return;
    }

    // Clip in homogeneous clip space before dividing by w. Missing the far
    // plane let sky/far geometry clamp to sz=1 and smear across the frame;
    // clipping all three planes keeps GL's clip volume.
    std::array<PcSoftwareVertex, 3> initial{{v0, v1, v2}};
    std::array<PcSoftwareVertex, 16> afterW;
    std::array<PcSoftwareVertex, 16> afterNear;
    std::array<PcSoftwareVertex, 16> clipped;

    int count = clipPolygon(initial.data(), 3, clipDistanceW, afterW.data());
    if (count < 3)
        return;
    count = clipPolygon(afterW.data(), count, clipDistanceNear, afterNear.data());
    if (count < 3)
        return;
    count = clipPolygon(afterNear.data(), count, clipDistanceFar, clipped.data());
    if (count < 3)
        return;

    for (int i = 0; i < count; ++i)
        mapToScreen(clipped[i], vpX, vpY, vpW, vpH);

    for (int i = 1; i + 1 < count; ++i)
        pcSoftwareDrawTriangle(clipped[0], clipped[i], clipped[i + 1]);
}

bool pcSoftwareDrawInterleaved(const RenderInterleavedMesh& mesh)
{
    if (mesh.data == nullptr || mesh.stride <= 0 || mesh.count <= 0)
        return false;

    const auto& state = pcSoftwareState();
    const PcSoftwareMatrix& mvp = pcSoftwareGetMvp();
    const auto isIdentityMatrix = [](const PcSoftwareMatrix& m) {
        const auto& v = m.values;
        return v[0] == 1.0f && v[5] == 1.0f && v[10] == 1.0f && v[15] == 1.0f &&
               v[1] == 0.0f && v[2] == 0.0f && v[3] == 0.0f &&
               v[4] == 0.0f && v[6] == 0.0f && v[7] == 0.0f &&
               v[8] == 0.0f && v[9] == 0.0f && v[11] == 0.0f &&
               v[12] == 0.0f && v[13] == 0.0f && v[14] == 0.0f;
    };
    const bool transformTex0 = !isIdentityMatrix(state.textureMatrices[0].top());
    const bool transformTex1 = !isIdentityMatrix(state.textureMatrices[1].top());
    const unsigned char* raw = static_cast<const unsigned char*>(mesh.data) +
                               static_cast<std::size_t>(mesh.first) * static_cast<std::size_t>(mesh.stride);

    static thread_local std::vector<PcSoftwareVertex> s_tempVertices;
    s_tempVertices.resize(mesh.count);
    auto& vertices = s_tempVertices;

    for (int i = 0; i < mesh.count; ++i)
    {
        const unsigned char* vSource = raw + static_cast<std::size_t>(i) * mesh.stride;
        auto& vert = vertices[i];

        // Position
        float objX = 0.0f, objY = 0.0f, objZ = 0.0f;
        if (mesh.positionShort)
        {
            const std::int16_t* p = reinterpret_cast<const std::int16_t*>(vSource);
            objX = static_cast<float>(p[0]);
            objY = static_cast<float>(p[1]);
            objZ = static_cast<float>(p[2]);
        }
        else
        {
            const float* p = reinterpret_cast<const float*>(vSource);
            objX = p[0];
            objY = p[1];
            objZ = p[2];
        }

        // Texture Unit 0
        if (mesh.hasTexture)
        {
            const float* p = reinterpret_cast<const float*>(vSource + mesh.texCoordOffset);
            vert.u0 = p[0];
            vert.v0 = p[1];
        }
        else
        {
            vert.u0 = state.currentTexCoord[0][0];
            vert.v0 = state.currentTexCoord[0][1];
        }

        // Color
        if (mesh.hasColor)
        {
            const unsigned char* c = vSource + mesh.colorOffset;
            vert.r = static_cast<float>(c[0]) * (1.0f / 255.0f);
            vert.g = static_cast<float>(c[1]) * (1.0f / 255.0f);
            vert.b = static_cast<float>(c[2]) * (1.0f / 255.0f);
            vert.a = static_cast<float>(c[3]) * (1.0f / 255.0f);
        }
        else
        {
            vert.r = state.currentColor[0];
            vert.g = state.currentColor[1];
            vert.b = state.currentColor[2];
            vert.a = state.currentColor[3];
        }

        // Normal
        if (mesh.hasNormals)
        {
            const std::int8_t* n = reinterpret_cast<const std::int8_t*>(vSource + mesh.normalOffset);
            vert.nx = static_cast<float>(n[0]) * (1.0f / 127.0f);
            vert.ny = static_cast<float>(n[1]) * (1.0f / 127.0f);
            vert.nz = static_cast<float>(n[2]) * (1.0f / 127.0f);
        }
        else
        {
            vert.nx = state.currentNormal[0];
            vert.ny = state.currentNormal[1];
            vert.nz = state.currentNormal[2];
        }

        // Brightness / Texture Unit 1. The packed shorts are already in the
        // 0..240 range GL consumes before the lightmap texture matrix.
        if (mesh.hasBrightness)
        {
            const std::int16_t* b = reinterpret_cast<const std::int16_t*>(vSource + mesh.brightnessOffset);
            vert.u1 = static_cast<float>(b[0]);
            vert.v1 = static_cast<float>(b[1]);
        }
        else
        {
            vert.u1 = state.currentTexCoord[1][0];
            vert.v1 = state.currentTexCoord[1][1];
        }

        if (transformTex0)
            applyTextureMatrix(state.textureMatrices[0].top(), vert.u0, vert.v0);
        if (transformTex1)
            applyTextureMatrix(state.textureMatrices[1].top(), vert.u1, vert.v1);

        // Lighting calculation if enabled
        if (state.lightingEnabled)
        {
            float tnx, tny, tnz;
            pcSoftwareTransformNormal(state.modelView.top(), vert.nx, vert.ny, vert.nz, tnx, tny, tnz);
            const float len = std::sqrt(tnx * tnx + tny * tny + tnz * tnz);
            if (len > 0.0001f)
            {
                tnx /= len;
                tny /= len;
                tnz /= len;
            }

            const float dot = std::max(0.0f, tnx * state.light0Dir[0] + tny * state.light0Dir[1] + tnz * state.light0Dir[2]);
            const float lr = state.ambientLight[0] + dot * state.light0Diffuse[0];
            const float lg = state.ambientLight[1] + dot * state.light0Diffuse[1];
            const float lb = state.ambientLight[2] + dot * state.light0Diffuse[2];

            vert.r = std::clamp(vert.r * lr, 0.0f, 1.0f);
            vert.g = std::clamp(vert.g * lg, 0.0f, 1.0f);
            vert.b = std::clamp(vert.b * lb, 0.0f, 1.0f);
        }

        // Transform position to clip space
        pcSoftwareTransformVec4(mvp, objX, objY, objZ, 1.0f, vert.x, vert.y, vert.z, vert.w);
    }

    // Assemble and rasterize primitives
    switch (mesh.primitive)
    {
    case RenderPrimitive::Triangles:
        for (int i = 0; i + 2 < mesh.count; i += 3)
            clipAndDrawTriangle(vertices[i], vertices[i + 1], vertices[i + 2]);
        break;

    case RenderPrimitive::Quads:
        for (int i = 0; i + 3 < mesh.count; i += 4)
        {
            clipAndDrawTriangle(vertices[i], vertices[i + 1], vertices[i + 2]);
            clipAndDrawTriangle(vertices[i], vertices[i + 2], vertices[i + 3]);
        }
        break;

    case RenderPrimitive::TriangleStrip:
        for (int i = 0; i + 2 < mesh.count; ++i)
        {
            if ((i & 1) == 0)
                clipAndDrawTriangle(vertices[i], vertices[i + 1], vertices[i + 2]);
            else
                clipAndDrawTriangle(vertices[i], vertices[i + 2], vertices[i + 1]);
        }
        break;

    case RenderPrimitive::TriangleFan:
        for (int i = 1; i + 1 < mesh.count; ++i)
            clipAndDrawTriangle(vertices[0], vertices[i], vertices[i + 1]);
        break;

    case RenderPrimitive::Lines:
        for (int i = 0; i + 1 < mesh.count; i += 2)
        {
            PcSoftwareVertex a = vertices[i];
            PcSoftwareVertex b = vertices[i + 1];
            if (clipLine(a, b))
            {
                mapToScreen(a, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                mapToScreen(b, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                pcSoftwareDrawLine(a, b);
            }
        }
        break;

    case RenderPrimitive::LineStrip:
        for (int i = 0; i + 1 < mesh.count; ++i)
        {
            PcSoftwareVertex a = vertices[i];
            PcSoftwareVertex b = vertices[i + 1];
            if (clipLine(a, b))
            {
                mapToScreen(a, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                mapToScreen(b, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                pcSoftwareDrawLine(a, b);
            }
        }
        break;

    case RenderPrimitive::LineLoop:
        for (int i = 0; i < mesh.count; ++i)
        {
            const int next = (i + 1 < mesh.count) ? (i + 1) : 0;
            PcSoftwareVertex a = vertices[i];
            PcSoftwareVertex b = vertices[next];
            if (clipLine(a, b))
            {
                mapToScreen(a, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                mapToScreen(b, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                pcSoftwareDrawLine(a, b);
            }
        }
        break;

    case RenderPrimitive::Points:
        for (int i = 0; i < mesh.count; ++i)
        {
            if (vertexIsVisible(vertices[i]))
            {
                PcSoftwareVertex point = vertices[i];
                mapToScreen(point, state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                pcSoftwareDrawPoint(point);
            }
        }
        break;
    }

    return true;
}

#endif
