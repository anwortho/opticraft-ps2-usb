#include "pc/render/PcRenderBackendApi.h"

#if PLATFORM_PC

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "pc/render/software/PcSoftwareContext.h"
#include "pc/render/software/PcSoftwareDisplayLists.h"
#include "pc/render/software/PcSoftwareInternal.h"
#include "pc/render/software/PcSoftwareMatrix.h"
#include "pc/render/software/PcSoftwareRasterizer.h"
#include "pc/render/software/PcSoftwareTextures.h"

namespace
{
int g_nextOcclusionQuery = 1;

// Game code uses the real GL constants (GL_TEXTURE0/GL_TEXTURE1) when it
// switches samplers. The software backend keeps a compact array of two units,
// so translate those constants -- and the small indices some callers pass --
// into array slots. Accepting only 0/1 previously made every lightmap call
// silently operate on unit 0, replacing the terrain sampler instead of the
// lightmap sampler.
int textureUnitIndex(int textureUnit)
{
    if (textureUnit == 0x84C0 || textureUnit == 0) // GL_TEXTURE0
        return 0;
    if (textureUnit == 0x84C1 || textureUnit == 1) // GL_TEXTURE1
        return 1;
    return -1;
}
}

namespace PcSoftwareRenderBackend
{

void renderEnable(RenderCapability capability)
{
    auto& s = pcSoftwareState();
    switch (capability)
    {
    case RenderCapability::Texture2D:
        if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
            s.textureEnabled[s.activeTextureUnit] = true;
        break;
    case RenderCapability::DepthTest:
        s.depthTestEnabled = true;
        break;
    case RenderCapability::Blend:
        s.blendEnabled = true;
        break;
    case RenderCapability::AlphaTest:
        s.alphaTestEnabled = true;
        break;
    case RenderCapability::CullFace:
        s.cullEnabled = true;
        break;
    case RenderCapability::Lighting:
        s.lightingEnabled = true;
        break;
    case RenderCapability::Light0:
        s.light0Enabled = true;
        break;
    case RenderCapability::Fog:
        s.fogEnabled = true;
        break;
    case RenderCapability::ColorMaterial:
        s.colorMaterialEnabled = true;
        break;
    case RenderCapability::PolygonOffsetFill:
        s.polygonOffsetEnabled = true;
        break;
    default:
        break;
    }
}

void renderDisable(RenderCapability capability)
{
    auto& s = pcSoftwareState();
    switch (capability)
    {
    case RenderCapability::Texture2D:
        if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
            s.textureEnabled[s.activeTextureUnit] = false;
        break;
    case RenderCapability::DepthTest:
        s.depthTestEnabled = false;
        break;
    case RenderCapability::Blend:
        s.blendEnabled = false;
        break;
    case RenderCapability::AlphaTest:
        s.alphaTestEnabled = false;
        break;
    case RenderCapability::CullFace:
        s.cullEnabled = false;
        break;
    case RenderCapability::Lighting:
        s.lightingEnabled = false;
        break;
    case RenderCapability::Light0:
        s.light0Enabled = false;
        break;
    case RenderCapability::Fog:
        s.fogEnabled = false;
        break;
    case RenderCapability::ColorMaterial:
        s.colorMaterialEnabled = false;
        break;
    case RenderCapability::PolygonOffsetFill:
        s.polygonOffsetEnabled = false;
        break;
    default:
        break;
    }
}

void renderBlendFunc(RenderBlendFactor source, RenderBlendFactor destination)
{
    auto& s = pcSoftwareState();
    s.blendSrc = source;
    s.blendDst = destination;
}

void renderDepthMask(bool enabled)
{
    pcSoftwareState().depthMaskEnabled = enabled;
}

void renderDepthFunc(RenderCompare function)
{
    pcSoftwareState().depthFunc = function;
}

void renderAlphaFunc(RenderCompare function, float reference)
{
    auto& s = pcSoftwareState();
    s.alphaFunc = function;
    s.alphaRef = reference;
}

void renderCullFace(RenderFace face)
{
    pcSoftwareState().cullFace = face;
}

void renderColorMask(bool red, bool green, bool blue, bool alpha)
{
    auto& s = pcSoftwareState();
    s.colorMaskR = red;
    s.colorMaskG = green;
    s.colorMaskB = blue;
    s.colorMaskA = alpha;
}

void renderBindTexture(int texture)
{
    auto& s = pcSoftwareState();
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordBindTexture(texture);
    pcSoftwareBindTexture(s.activeTextureUnit, texture);
}

void renderSetActiveTextureUnit(int textureUnit)
{
    const int unit = textureUnitIndex(textureUnit);
    if (unit >= 0)
        pcSoftwareState().activeTextureUnit = unit;
}

void renderSetClientActiveTextureUnit(int textureUnit)
{
    const int unit = textureUnitIndex(textureUnit);
    if (unit >= 0)
        pcSoftwareState().clientTextureUnit = unit;
}

void renderSetMultiTextureCoord(int textureUnit, float u, float v)
{
    const int unit = textureUnitIndex(textureUnit);
    if (unit >= 0)
    {
        pcSoftwareState().currentTexCoord[unit][0] = u;
        pcSoftwareState().currentTexCoord[unit][1] = v;
    }
}

void renderSetLightmapColors(const std::uint32_t* colors, int count)
{
    (void)colors;
    (void)count;
}

void renderColor4f(float r, float g, float b, float a)
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordColor4f(r, g, b, a);
    pcSoftwareState().currentColor = {{r, g, b, a}};
}

void renderColor3f(float r, float g, float b)
{
    renderColor4f(r, g, b, 1.0f);
}

void renderNormal3f(float x, float y, float z)
{
    pcSoftwareState().currentNormal = {{x, y, z}};
}

void renderGenerateTextures(int count, int* textures)
{
    pcSoftwareGenerateTextures(count, textures);
}

void renderDeleteTextures(int count, const int* textures)
{
    pcSoftwareDeleteTextures(count, textures);
}

void renderTextureSubImageRgba(int level, int x, int y, int width, int height, const void* pixels)
{
    pcSoftwareTextureSubImageRgba(level, x, y, width, height, pixels);
}

void renderTextureImageRgba(int level, int width, int height, const void* pixels)
{
    pcSoftwareTextureImageRgba(level, width, height, pixels);
}

void renderTextureParameters(bool blur, bool mipmaps, bool clamp)
{
    pcSoftwareTextureParameters(blur, mipmaps, clamp);
}

void renderApplyTextureQuality(bool blur, int mipmapLevel, bool mipmapLinear, int anisotropy)
{
    (void)mipmapLevel;
    (void)mipmapLinear;
    (void)anisotropy;
    pcSoftwareTextureParameters(blur, false, false);
}

int renderGetMaxAnisotropy()
{
    return 1;
}

int renderGetMaxSamples()
{
    return 0;
}

bool renderTextureBeginUpload(int texture, int width, int height, int maxLevel,
                              bool blur, bool clamp, bool tileAtlas, bool highPrecision)
{
    return pcSoftwareTextureBeginUpload(texture, width, height, maxLevel, blur, clamp, tileAtlas, highPrecision);
}

bool renderTextureIsValid(int texture)
{
    return pcSoftwareTextureIsValid(texture);
}

void renderResetResources()
{
    pcSoftwareResetTextures();
    pcSoftwareResetDisplayLists();
}

void renderFogf(RenderFogParameter parameter, float value)
{
    auto& s = pcSoftwareState();
    switch (parameter)
    {
    case RenderFogParameter::Start:   s.fogStart = value; break;
    case RenderFogParameter::End:     s.fogEnd = value; break;
    case RenderFogParameter::Density: s.fogDensity = value; break;
    default: break;
    }
}

void renderFogi(RenderFogParameter parameter, RenderFogMode value)
{
    if (parameter == RenderFogParameter::Mode)
        pcSoftwareState().fogMode = value;
}

void renderFogColor(const float* values)
{
    if (values != nullptr)
    {
        auto& s = pcSoftwareState();
        s.fogColor[0] = values[0];
        s.fogColor[1] = values[1];
        s.fogColor[2] = values[2];
        s.fogColor[3] = values[3];
    }
}

void renderLightfv(int lightIndex, RenderLightParameter parameter, const float* values)
{
    if (lightIndex == 0 && values != nullptr)
    {
        auto& s = pcSoftwareState();
        switch (parameter)
        {
        case RenderLightParameter::Position:
        {
            float len = std::sqrt(values[0] * values[0] + values[1] * values[1] + values[2] * values[2]);
            if (len > 0.0001f)
                s.light0Dir = {{values[0] / len, values[1] / len, values[2] / len, 0.0f}};
            break;
        }
        case RenderLightParameter::Diffuse:
            s.light0Diffuse = {{values[0], values[1], values[2], values[3]}};
            break;
        default:
            break;
        }
    }
}

void renderLightModelAmbient(const float* values)
{
    if (values != nullptr)
        pcSoftwareState().ambientLight = {{values[0], values[1], values[2], values[3]}};
}

void renderColorMaterial(RenderFace face, RenderColorMaterialMode mode)
{
    (void)face;
    (void)mode;
}

void renderShadeModel(RenderShadeModel model)
{
    pcSoftwareState().shadeModel = model;
}

void renderClear(unsigned int mask)
{
    auto& colorBuf = pcSoftwareColorBuffer();
    auto& depthBuf = pcSoftwareDepthBuffer();
    const auto& s = pcSoftwareState();

    if (mask & RenderClearMask::Color)
    {
        const std::uint32_t ur = static_cast<std::uint32_t>(std::clamp(s.clearColor[0] * 255.0f, 0.0f, 255.0f));
        const std::uint32_t ug = static_cast<std::uint32_t>(std::clamp(s.clearColor[1] * 255.0f, 0.0f, 255.0f));
        const std::uint32_t ub = static_cast<std::uint32_t>(std::clamp(s.clearColor[2] * 255.0f, 0.0f, 255.0f));
        const std::uint32_t c = 0xFF000000u | (ur << 16) | (ug << 8) | ub;
        std::fill(colorBuf.begin(), colorBuf.end(), c);
    }
    if (mask & RenderClearMask::Depth)
    {
        std::fill(depthBuf.begin(), depthBuf.end(), static_cast<float>(s.clearDepth));
    }
}

void renderFinishGpu()
{
}

void renderSubmitFrame()
{
}

void renderClearColor(float r, float g, float b, float a)
{
    pcSoftwareState().clearColor = {{r, g, b, a}};
}

void renderClearDepth(double depth)
{
    pcSoftwareState().clearDepth = depth;
}

void renderPolygonOffset(float factor, float units)
{
    auto& s = pcSoftwareState();
    s.polygonOffsetFactor = factor;
    s.polygonOffsetUnits = units;
}

void renderLineWidth(float width)
{
    pcSoftwareState().lineWidth = width;
}

void renderViewport(int x, int y, int width, int height)
{
    auto& s = pcSoftwareState();
    s.viewport = {{x, y, width, height}};
}

void renderGetViewport(int* values)
{
    if (values != nullptr)
    {
        const auto& vp = pcSoftwareState().viewport;
        values[0] = vp[0];
        values[1] = vp[1];
        values[2] = vp[2];
        values[3] = vp[3];
    }
}

void renderGetMatrix(RenderMatrixQuery query, float* values)
{
    if (values == nullptr)
        return;
    const auto& s = pcSoftwareState();
    switch (query)
    {
    case RenderMatrixQuery::ModelView:
        std::memcpy(values, s.modelView.top().values.data(), sizeof(float) * 16);
        break;
    case RenderMatrixQuery::Projection:
        std::memcpy(values, s.projection.top().values.data(), sizeof(float) * 16);
        break;
    case RenderMatrixQuery::Texture:
        if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
            std::memcpy(values, s.textureMatrices[s.activeTextureUnit].top().values.data(), sizeof(float) * 16);
        break;
    }
}

const unsigned char* renderGetString(RenderStringQuery query)
{
    switch (query)
    {
    case RenderStringQuery::Vendor:
        return reinterpret_cast<const unsigned char*>("OptiCraft");
    case RenderStringQuery::Renderer:
        return reinterpret_cast<const unsigned char*>("OptiCraft Software Rasterizer");
    case RenderStringQuery::Version:
        return reinterpret_cast<const unsigned char*>("1.2 Software (CPU)");
    case RenderStringQuery::Extensions:
        return reinterpret_cast<const unsigned char*>("");
    }
    return reinterpret_cast<const unsigned char*>("");
}

bool renderSupportsFeature(RenderFeature feature)
{
    switch (feature)
    {
    // Exponential fog needs an exp() per software-shaded pixel. Linear fog is
    // a handful of arithmetic operations, so keep the CPU renderer on the
    // cheap path even when the user asks for fancy fog.
    case RenderFeature::FancyFogDistance: return false;
    case RenderFeature::OcclusionQuery:   return true;
    case RenderFeature::Mipmaps:          return false;
    case RenderFeature::AnisotropicFiltering: return false;
    case RenderFeature::MultisampleAntialiasing: return false;
    }
    return false;
}

unsigned int renderGetError()
{
    return 0;
}

void renderFogHint(RenderHintMode mode)
{
    (void)mode;
}

void renderMatrixMode(RenderMatrixMode mode)
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordMatrixMode(mode);
    pcSoftwareState().matrixMode = mode;
}

void renderLoadIdentity()
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordLoadIdentity();

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView)
        s.modelView.top() = pcSoftwareMatrixIdentity();
    else if (s.matrixMode == RenderMatrixMode::Projection)
        s.projection.top() = pcSoftwareMatrixIdentity();
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
        s.textureMatrices[s.activeTextureUnit].top() = pcSoftwareMatrixIdentity();

    pcSoftwareMarkMvpDirty();
}

void renderPushMatrix()
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordPushMatrix();

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView)
        s.modelView.values.push_back(s.modelView.top());
    else if (s.matrixMode == RenderMatrixMode::Projection)
        s.projection.values.push_back(s.projection.top());
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
        s.textureMatrices[s.activeTextureUnit].values.push_back(s.textureMatrices[s.activeTextureUnit].top());
}

void renderPopMatrix()
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordPopMatrix();

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView && s.modelView.values.size() > 1)
        s.modelView.values.pop_back();
    else if (s.matrixMode == RenderMatrixMode::Projection && s.projection.values.size() > 1)
        s.projection.values.pop_back();
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2 &&
             s.textureMatrices[s.activeTextureUnit].values.size() > 1)
        s.textureMatrices[s.activeTextureUnit].values.pop_back();

    pcSoftwareMarkMvpDirty();
}

void renderTranslate(float x, float y, float z)
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordTranslate(x, y, z);

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView)
        s.modelView.top() = pcSoftwareMatrixMultiply(s.modelView.top(), pcSoftwareMatrixTranslation(x, y, z));
    else if (s.matrixMode == RenderMatrixMode::Projection)
        s.projection.top() = pcSoftwareMatrixMultiply(s.projection.top(), pcSoftwareMatrixTranslation(x, y, z));
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
        s.textureMatrices[s.activeTextureUnit].top() = pcSoftwareMatrixMultiply(s.textureMatrices[s.activeTextureUnit].top(), pcSoftwareMatrixTranslation(x, y, z));

    pcSoftwareMarkMvpDirty();
}

void renderRotate(float angle, float x, float y, float z)
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordRotate(angle, x, y, z);

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView)
        s.modelView.top() = pcSoftwareMatrixMultiply(s.modelView.top(), pcSoftwareMatrixRotation(angle, x, y, z));
    else if (s.matrixMode == RenderMatrixMode::Projection)
        s.projection.top() = pcSoftwareMatrixMultiply(s.projection.top(), pcSoftwareMatrixRotation(angle, x, y, z));
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
        s.textureMatrices[s.activeTextureUnit].top() =
            pcSoftwareMatrixMultiply(s.textureMatrices[s.activeTextureUnit].top(),
                                     pcSoftwareMatrixRotation(angle, x, y, z));

    pcSoftwareMarkMvpDirty();
}

void renderScale(float x, float y, float z)
{
    if (pcSoftwareDisplayListRecording())
        pcSoftwareRecordScale(x, y, z);

    auto& s = pcSoftwareState();
    if (s.matrixMode == RenderMatrixMode::ModelView)
        s.modelView.top() = pcSoftwareMatrixMultiply(s.modelView.top(), pcSoftwareMatrixScale(x, y, z));
    else if (s.matrixMode == RenderMatrixMode::Projection)
        s.projection.top() = pcSoftwareMatrixMultiply(s.projection.top(), pcSoftwareMatrixScale(x, y, z));
    else if (s.activeTextureUnit >= 0 && s.activeTextureUnit < 2)
        s.textureMatrices[s.activeTextureUnit].top() =
            pcSoftwareMatrixMultiply(s.textureMatrices[s.activeTextureUnit].top(),
                                     pcSoftwareMatrixScale(x, y, z));

    pcSoftwareMarkMvpDirty();
}

void renderScaleDouble(double x, double y, double z)
{
    renderScale(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
}

void renderFrustum(double left, double right, double bottom, double top, double nearValue, double farValue)
{
    auto& s = pcSoftwareState();
    s.projection.top() = pcSoftwareMatrixMultiply(s.projection.top(), pcSoftwareMatrixFrustum(left, right, bottom, top, nearValue, farValue));
    pcSoftwareMarkMvpDirty();
}

void renderOrtho(double left, double right, double bottom, double top, double nearValue, double farValue)
{
    auto& s = pcSoftwareState();
    s.projection.top() = pcSoftwareMatrixMultiply(s.projection.top(), pcSoftwareMatrixOrtho(left, right, bottom, top, nearValue, farValue));
    pcSoftwareMarkMvpDirty();
}

int renderGenerateDisplayLists(int count)
{
    return pcSoftwareGenerateDisplayLists(count);
}

void renderDeleteDisplayLists(int first, int count)
{
    pcSoftwareDeleteDisplayLists(first, count);
}

void renderBeginDisplayList(int list)
{
    pcSoftwareBeginDisplayList(list);
}

void renderEndDisplayList()
{
    pcSoftwareEndDisplayList();
}

void renderCallDisplayList(int list)
{
    pcSoftwareCallDisplayList(list);
}

void renderCallDisplayLists(int count, const int* lists)
{
    pcSoftwareCallDisplayLists(count, lists);
}

void renderGenerateOcclusionQueries(int count, int* queries)
{
    if (queries == nullptr || count <= 0)
        return;
    for (int i = 0; i < count; ++i)
        queries[i] = g_nextOcclusionQuery++;
}

void renderBeginOcclusionQuery(int query)
{
    auto& s = pcSoftwareState();
    s.activeOcclusionQuery = query;
    s.occlusionSamples = 0;
}

void renderEndOcclusionQuery()
{
    pcSoftwareState().activeOcclusionQuery = 0;
}

bool renderOcclusionQueryResultAvailable(int query)
{
    (void)query;
    return true;
}

unsigned int renderOcclusionQueryResult(int query)
{
    (void)query;
    return pcSoftwareState().occlusionSamples;
}

bool renderReadPixelsRgb(int x, int y, int width, int height, void* pixels)
{
    if (pixels == nullptr || width <= 0 || height <= 0)
        return false;
    const auto& colorBuf = pcSoftwareColorBuffer();
    const int fbW = pcSoftwareBufferWidth();
    const int fbH = pcSoftwareBufferHeight();
    if (colorBuf.empty() || fbW <= 0 || fbH <= 0)
        return false;

    unsigned char* dst = static_cast<unsigned char*>(pixels);
    for (int row = 0; row < height; ++row)
    {
        const int srcY = y + row;
        if (srcY < 0 || srcY >= fbH)
            continue;
        for (int col = 0; col < width; ++col)
        {
            const int srcX = x + col;
            if (srcX < 0 || srcX >= fbW)
                continue;
            const std::uint32_t val = colorBuf[static_cast<std::size_t>(srcY) * fbW + srcX];
            const std::size_t dstIdx = (static_cast<std::size_t>(row) * width + col) * 3u;
            dst[dstIdx + 0] = (val >> 16) & 0xFF; // R
            dst[dstIdx + 1] = (val >> 8) & 0xFF;  // G
            dst[dstIdx + 2] = val & 0xFF;         // B
        }
    }
    return true;
}

bool renderCopyFramebufferToBoundTexture(int x, int y, int width, int height)
{
    const int texId = pcSoftwareGetBoundTexture(0);
    if (texId <= 0 || width <= 0 || height <= 0)
        return false;
    auto* rec = pcSoftwareGetTextureRecord(texId);
    if (rec == nullptr)
        return false;

    rec->width = width;
    rec->height = height;
    rec->pixels.resize(static_cast<std::size_t>(width) * height);

    const auto& colorBuf = pcSoftwareColorBuffer();
    const int fbW = pcSoftwareBufferWidth();
    const int fbH = pcSoftwareBufferHeight();

    for (int row = 0; row < height; ++row)
    {
        const int srcY = y + row;
        if (srcY < 0 || srcY >= fbH)
            continue;
        for (int col = 0; col < width; ++col)
        {
            const int srcX = x + col;
            if (srcX < 0 || srcX >= fbW)
                continue;
            rec->pixels[static_cast<std::size_t>(row) * width + col] =
                colorBuf[static_cast<std::size_t>(srcY) * fbW + srcX];
        }
    }
    return true;
}

void renderSetLegacyPresentationGamma(bool enabled)
{
    (void)enabled;
}

bool renderDrawInterleaved(const RenderInterleavedMesh& mesh)
{
    if (pcSoftwareDisplayListRecording())
    {
        pcSoftwareRecordDraw(mesh);
        return true;
    }
    return pcSoftwareDrawInterleaved(mesh);
}

bool renderCaptureInterleaved(const RenderInterleavedMesh& mesh, RenderCapturedMesh& out, bool append)
{
    if (mesh.data == nullptr || mesh.stride <= 0 || mesh.count <= 0)
        return false;
    if (!append)
        out.clear();
    if (!out.empty() && (out.stride != mesh.stride || out.primitive != mesh.primitive ||
        out.positionShort != mesh.positionShort ||
        out.hasTexture != mesh.hasTexture || (mesh.hasTexture && out.texCoordOffset != mesh.texCoordOffset) ||
        out.hasColor != mesh.hasColor || (mesh.hasColor && out.colorOffset != mesh.colorOffset) ||
        out.hasNormals != mesh.hasNormals || (mesh.hasNormals && out.normalOffset != mesh.normalOffset) ||
        out.hasBrightness != mesh.hasBrightness || (mesh.hasBrightness && out.brightnessOffset != mesh.brightnessOffset)))
        return false;

    if (out.empty())
    {
        out.stride = mesh.stride;
        out.primitive = mesh.primitive;
        out.positionShort = mesh.positionShort;
        out.hasTexture = mesh.hasTexture;
        out.texCoordOffset = mesh.texCoordOffset;
        out.hasColor = mesh.hasColor;
        out.colorOffset = mesh.colorOffset;
        out.hasNormals = mesh.hasNormals;
        out.normalOffset = mesh.normalOffset;
        out.hasBrightness = mesh.hasBrightness;
        out.brightnessOffset = mesh.brightnessOffset;
    }

    const unsigned char* src = static_cast<const unsigned char*>(mesh.data) +
                               static_cast<std::size_t>(mesh.first) * static_cast<std::size_t>(mesh.stride);
    const std::size_t bytes = static_cast<std::size_t>(mesh.count) * static_cast<std::size_t>(mesh.stride);
    const std::size_t oldWords = out.raw.size();
    out.raw.resize(oldWords + (bytes + 3u) / 4u);
    std::memcpy(reinterpret_cast<unsigned char*>(out.raw.data()) + oldWords * 4u, src, bytes);
    out.vertexCount += mesh.count;
    return true;
}

bool renderDrawCaptured(const RenderCapturedMesh& mesh)
{
    if (mesh.empty())
        return false;
    RenderInterleavedMesh view;
    view.data = mesh.raw.data();
    view.stride = mesh.stride;
    view.first = 0;
    view.count = mesh.vertexCount;
    view.primitive = mesh.primitive;
    view.positionShort = mesh.positionShort;
    view.hasTexture = mesh.hasTexture;
    view.texCoordOffset = mesh.texCoordOffset;
    view.hasColor = mesh.hasColor;
    view.colorOffset = mesh.colorOffset;
    view.hasNormals = mesh.hasNormals;
    view.normalOffset = mesh.normalOffset;
    view.hasBrightness = mesh.hasBrightness;
    view.brightnessOffset = mesh.brightnessOffset;
    return PcSoftwareRenderBackend::renderDrawInterleaved(view);
}

}

#endif
