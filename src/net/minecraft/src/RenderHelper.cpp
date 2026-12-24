#include "RenderHelper.h"
#include "Vec3D.h"
#include "platform/PlatformTuning.h"
#include "platform/RenderAPI.h"
#include "platform/RenderLightingProfile.h"

#include <cmath>

std::vector<float> RenderHelper::field_1695_a(16);

RenderHelper::RenderHelper() {
}

void RenderHelper::disableStandardItemLighting() {
    renderDisable(RenderCapability::Lighting);
    renderDisable(RenderCapability::Light0);
    renderDisable(RenderCapability::Light1);
    renderDisable(RenderCapability::ColorMaterial);
}

void RenderHelper::enableStandardItemLighting() {
    renderEnable(RenderCapability::Lighting);
    renderEnable(RenderCapability::Light0);
    renderEnable(RenderCapability::Light1);
    renderEnable(RenderCapability::ColorMaterial);
    renderColorMaterial(RenderFace::FrontAndBack, RenderColorMaterialMode::AmbientAndDiffuse);
    const RenderLightingProfile lightingProfile = renderGetStandardItemLightingProfile();
    const float f = lightingProfile.ambient;
    const float f1 = lightingProfile.diffuse;
    const float f2 = 0.0f;
    // Stack arrays keep the per-frame GUI lighting setup allocation-free on the
    // consoles (the old vectors heap-allocated once per light property).
    float light0Pos[4];
    float light1Pos[4];
#if PLATFORM_FLOAT_VERTEX_MATH
    const float lightX = 0.2f;
    const float lightY = 1.0f;
    const float lightZ = -0.7f;
    const float inverseLightLength = 1.0f / std::sqrt(lightX * lightX + lightY * lightY + lightZ * lightZ);
    light0Pos[0] = lightX * inverseLightLength;
    light0Pos[1] = lightY * inverseLightLength;
    light0Pos[2] = lightZ * inverseLightLength;
    light0Pos[3] = 0.0f;
    light1Pos[0] = -light0Pos[0];
    light1Pos[1] = light0Pos[1];
    light1Pos[2] = -light0Pos[2];
    light1Pos[3] = 0.0f;
#else
    Vec3D* vec3d = Vec3D::createVector(0.20000000298023224, 1.0, -0.69999998807907104);
    vec3d = vec3d->normalize();
    light0Pos[0] = static_cast<float>(vec3d->xCoord);
    light0Pos[1] = static_cast<float>(vec3d->yCoord);
    light0Pos[2] = static_cast<float>(vec3d->zCoord);
    light0Pos[3] = 0.0f;
    vec3d = Vec3D::createVector(-0.20000000298023224, 1.0, 0.69999998807907104);
    vec3d = vec3d->normalize();
    light1Pos[0] = static_cast<float>(vec3d->xCoord);
    light1Pos[1] = static_cast<float>(vec3d->yCoord);
    light1Pos[2] = static_cast<float>(vec3d->zCoord);
    light1Pos[3] = 0.0f;
#endif
    const float diffuse[4] = {f1, f1, f1, 1.0f};
    const float ambient[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    const float specular[4] = {f2, f2, f2, 1.0f};
    const float modelAmbient[4] = {f, f, f, 1.0f};

    renderLightfv(0, RenderLightParameter::Position, light0Pos);
    renderLightfv(0, RenderLightParameter::Diffuse, diffuse);
    renderLightfv(0, RenderLightParameter::Ambient, ambient);
    renderLightfv(0, RenderLightParameter::Specular, specular);

    renderLightfv(1, RenderLightParameter::Position, light1Pos);
    renderLightfv(1, RenderLightParameter::Diffuse, diffuse);
    renderLightfv(1, RenderLightParameter::Ambient, ambient);
    renderLightfv(1, RenderLightParameter::Specular, specular);

    renderShadeModel(RenderShadeModel::Flat);
    renderLightModelAmbient(modelAmbient);
}

void RenderHelper::enableGUIStandardItemLighting() {
    renderPushMatrix();
    renderRotate(-30.0f, 0.0f, 1.0f, 0.0f);
    renderRotate(165.0f, 1.0f, 0.0f, 0.0f);
    enableStandardItemLighting();
    renderPopMatrix();
}

std::vector<float> RenderHelper::createFloatBufferFromDoubles(double d, double d1, double d2, double d3) {
    return createFloatBuffer((float)d, (float)d1, (float)d2, (float)d3);
}

std::vector<float> RenderHelper::createFloatBuffer(float f, float f1, float f2, float f3) {
    std::vector<float> buffer(4);
    buffer[0] = f;
    buffer[1] = f1;
    buffer[2] = f2;
    buffer[3] = f3;
    return buffer;
}
