#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include "platform/RenderAPI.h"

void pcSoftwareBeginDisplayList(int list);
void pcSoftwareEndDisplayList();
bool pcSoftwareDisplayListRecording();
void pcSoftwareCallDisplayList(int list);
void pcSoftwareCallDisplayLists(int count, const int* lists);
int  pcSoftwareGenerateDisplayLists(int count);
void pcSoftwareDeleteDisplayLists(int first, int count);
void pcSoftwareResetDisplayLists();

void pcSoftwareRecordDraw(const RenderInterleavedMesh& mesh);
void pcSoftwareRecordTranslate(float x, float y, float z);
void pcSoftwareRecordRotate(float angle, float x, float y, float z);
void pcSoftwareRecordScale(float x, float y, float z);
void pcSoftwareRecordPushMatrix();
void pcSoftwareRecordPopMatrix();
void pcSoftwareRecordLoadIdentity();
void pcSoftwareRecordMatrixMode(RenderMatrixMode mode);
void pcSoftwareRecordBindTexture(int texture);
void pcSoftwareRecordColor4f(float r, float g, float b, float a);
void pcSoftwareRecordColor3f(float r, float g, float b);

#endif
