#include "pc/render/software/PcSoftwareContext.h"

#if PLATFORM_PC

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <GLFW/glfw3.h>

#if defined(MC_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <windows.h>
#else
#include <glad/glad.h>
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#endif

namespace
{
GLFWwindow* g_window = nullptr;
int g_bufferWidth = 854;
int g_bufferHeight = 480;
std::vector<std::uint32_t> g_colorBuffer;
std::vector<float> g_depthBuffer;
bool g_resizePending = false;
#if !defined(MC_WIN32)
GLuint g_blitTexture = 0;
#endif

// Software rendering follows the window drawable at native resolution, just
// like GL and D3D. OPTICRAFT_SOFTWARE_RENDER_SCALE is an explicit opt-in for
// slower machines (for example 0.5 for half-resolution); it is 1.0 by default.
double configuredRenderScale()
{
    const char* value = std::getenv("OPTICRAFT_SOFTWARE_RENDER_SCALE");
    if (value == nullptr || *value == '\0')
        return 1.0;

    char* end = nullptr;
    const double scale = std::strtod(value, &end);
    if (end == value || scale <= 0.0 || !std::isfinite(scale))
        return 1.0;
    return std::clamp(scale, 0.25, 2.0);
}

void computeBackBufferSize(int windowWidth, int windowHeight, int& width, int& height)
{
    const double scale = configuredRenderScale();
    width = std::max(1, static_cast<int>(std::floor(windowWidth * scale + 0.5)));
    height = std::max(1, static_cast<int>(std::floor(windowHeight * scale + 0.5)));
}

void updateBufferSize()
{
    if (g_window == nullptr)
        return;

    int windowWidth = 0;
    int windowHeight = 0;
    glfwGetFramebufferSize(g_window, &windowWidth, &windowHeight);
    if (windowWidth <= 0) windowWidth = 640;
    if (windowHeight <= 0) windowHeight = 360;

    int width = 0;
    int height = 0;
    computeBackBufferSize(windowWidth, windowHeight, width, height);

    if (width != g_bufferWidth || height != g_bufferHeight || g_colorBuffer.empty())
    {
        g_bufferWidth = width;
        g_bufferHeight = height;
        g_colorBuffer.assign(static_cast<std::size_t>(width) * height, 0xFF000000u);
        g_depthBuffer.assign(static_cast<std::size_t>(width) * height, 1.0f);

#if !defined(MC_WIN32)
        if (g_blitTexture != 0)
        {
            glBindTexture(GL_TEXTURE_2D, g_blitTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, g_bufferWidth, g_bufferHeight,
                         0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        }
#endif
    }
}
}

bool pcSoftwareInitialize(GLFWwindow* window)
{
    g_window = window;
    updateBufferSize();

#if !defined(MC_WIN32)
    glGenTextures(1, &g_blitTexture);
    glBindTexture(GL_TEXTURE_2D, g_blitTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, g_bufferWidth, g_bufferHeight,
                 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
#endif

    return true;
}

void pcSoftwareShutdown()
{
#if !defined(MC_WIN32)
    if (g_blitTexture != 0)
    {
        glDeleteTextures(1, &g_blitTexture);
        g_blitTexture = 0;
    }
#endif
    g_colorBuffer.clear();
    g_depthBuffer.clear();
    g_window = nullptr;
}

bool pcSoftwarePresent()
{
    if (g_window == nullptr || g_colorBuffer.empty())
        return false;

#if defined(MC_WIN32)
    HWND hwnd = glfwGetWin32Window(g_window);
    if (hwnd == nullptr)
        return false;

    HDC hdc = GetDC(hwnd);
    if (hdc == nullptr)
        return false;

    RECT clientRect{};
    GetClientRect(hwnd, &clientRect);
    const int winWidth = clientRect.right - clientRect.left;
    const int winHeight = clientRect.bottom - clientRect.top;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_bufferWidth;
    bmi.bmiHeader.biHeight = g_bufferHeight; // positive height = bottom-up DIB (GL row order)
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc,
                  0, 0, winWidth, winHeight,
                  0, 0, g_bufferWidth, g_bufferHeight,
                  g_colorBuffer.data(),
                  &bmi,
                  DIB_RGB_COLORS,
                  SRCCOPY);

    ReleaseDC(hwnd, hdc);
    return true;
#else
    int winWidth = 0;
    int winHeight = 0;
    glfwGetFramebufferSize(g_window, &winWidth, &winHeight);
    if (winWidth <= 0) winWidth = g_bufferWidth;
    if (winHeight <= 0) winHeight = g_bufferHeight;

    // Reset pipeline state for presentation blit
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glViewport(0, 0, winWidth, winHeight);

    glBindTexture(GL_TEXTURE_2D, g_blitTexture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g_bufferWidth, g_bufferHeight,
                    GL_BGRA, GL_UNSIGNED_BYTE, g_colorBuffer.data());

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glEnable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glfwSwapBuffers(g_window);
    return true;
#endif
}

void pcSoftwareRequestResize()
{
    g_resizePending = true;
}

bool pcSoftwareApplyPendingResize()
{
    if (!g_resizePending && !g_colorBuffer.empty())
        return false;

    g_resizePending = false;
    updateBufferSize();
    return true;
}

bool pcSoftwareGetBackBufferSize(int* width, int* height)
{
    if (width != nullptr)
        *width = g_bufferWidth;
    if (height != nullptr)
        *height = g_bufferHeight;
    return true;
}

std::vector<std::uint32_t>& pcSoftwareColorBuffer()
{
    return g_colorBuffer;
}

std::vector<float>& pcSoftwareDepthBuffer()
{
    return g_depthBuffer;
}

int pcSoftwareBufferWidth()
{
    return g_bufferWidth;
}

int pcSoftwareBufferHeight()
{
    return g_bufferHeight;
}

#endif
