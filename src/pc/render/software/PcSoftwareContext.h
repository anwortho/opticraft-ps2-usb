#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <cstdint>
#include <vector>

struct GLFWwindow;

bool pcSoftwareInitialize(GLFWwindow* window);
void pcSoftwareShutdown();
bool pcSoftwarePresent();
void pcSoftwareRequestResize();
bool pcSoftwareApplyPendingResize();
bool pcSoftwareGetBackBufferSize(int* width, int* height);

std::vector<std::uint32_t>& pcSoftwareColorBuffer();
std::vector<float>& pcSoftwareDepthBuffer();
int pcSoftwareBufferWidth();
int pcSoftwareBufferHeight();

#endif
