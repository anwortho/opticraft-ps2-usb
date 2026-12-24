#include "lwjgl/Display.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

#include "lwjgl/GLContext.h"

#include "external/GlfwException.h"
#include "pc/render/PcRenderBackend.h"
#if defined(MC_WIN32)
#include "pc/render/d3d9/PcD3D9Context.h"
#endif
#include "pc/render/software/PcSoftwareContext.h"

#include <GLFW/glfw3.h>

namespace lwjgl
{
namespace Display
{

static bool close_requested = false;

static DisplayMode current_display_mode(0, 0);

// The windowed rect, stashed when going fullscreen so setFullscreen(false)
// can restore it — GLFW needs the position and size handed back explicitly,
// where SDL remembered them itself.
static int windowed_x = 0, windowed_y = 0;
static int windowed_width = 854, windowed_height = 480;

namespace
{

// Everything the game renders into is sized in framebuffer pixels, which is
// what glViewport and the projection actually address. On HiDPI desktops
// (Windows display scaling, macOS backing scale) that is not the same as the
// window rect GLFW reports in screen coordinates; using the window rect made
// fullscreen render into a fraction of the drawable. The fallback keeps the
// pre-HiDPI behaviour if a platform cannot report a framebuffer size.
void queryFramebufferSize(GLFWwindow *window, int &width, int &height)
{
	width = 0;
	height = 0;
	if (window != nullptr)
		glfwGetFramebufferSize(window, &width, &height);
	if (width <= 0 || height <= 0)
	{
		if (window != nullptr)
			glfwGetWindowSize(window, &width, &height);
	}
	if (width <= 0)
		width = 1;
	if (height <= 0)
		height = 1;
}

void refreshDisplayMode(GLFWwindow *window, bool fullscreen)
{
	int width, height;
	if (pcRenderBackendIsSoftware())
	{
		// The game renders into the software back buffer, which tracks the
		// window drawable (unless an explicit render-scale override is set).
		// Pick up any resize latched by the GLFW callbacks so getWidth() and
		// getHeight() match the pixels the rasterizer actually fills.
		pcSoftwareApplyPendingResize();
		pcSoftwareGetBackBufferSize(&width, &height);
		if (width <= 0) width = 1;
		if (height <= 0) height = 1;
	}
	else
	{
		queryFramebufferSize(window, width, height);
	}

	if (!fullscreen)
	{
		current_display_mode = DisplayMode(width, height);
		return;
	}

	int refresh = 0;
	GLFWmonitor *monitor = glfwGetPrimaryMonitor();
	if (monitor != nullptr)
	{
		const GLFWvidmode *mode = glfwGetVideoMode(monitor);
		if (mode != nullptr)
			refresh = mode->refreshRate;
	}
	current_display_mode = DisplayMode(width, height, 32, refresh);
}

// The windowed size handed to glfwSetWindowSize/glfwSetWindowMonitor is in
// screen coordinates, while the game's display size is in framebuffer pixels.
// Convert through the ratio the window is currently using so a HiDPI restore
// does not ask the window manager for a rect twice the intended size.
void framebufferToWindowSize(GLFWwindow *window, int framebuffer_width,
                             int framebuffer_height, int &window_width, int &window_height)
{
	int current_window_width = 0, current_window_height = 0;
	int current_framebuffer_width = 0, current_framebuffer_height = 0;
	if (window != nullptr)
	{
		glfwGetWindowSize(window, &current_window_width, &current_window_height);
		glfwGetFramebufferSize(window, &current_framebuffer_width, &current_framebuffer_height);
	}

	const double scale_x = (current_window_width > 0 && current_framebuffer_width > 0)
		? static_cast<double>(current_framebuffer_width) / static_cast<double>(current_window_width)
		: 1.0;
	const double scale_y = (current_window_height > 0 && current_framebuffer_height > 0)
		? static_cast<double>(current_framebuffer_height) / static_cast<double>(current_window_height)
		: 1.0;

	window_width = std::max(1, static_cast<int>(std::lround(framebuffer_width / scale_x)));
	window_height = std::max(1, static_cast<int>(std::lround(framebuffer_height / scale_y)));
}

}

namespace detail
{

void requestClose()
{
	close_requested = true;
}

}

// Display functions
void setDisplayMode(const DisplayMode &display_mode)
{
	if (!display_mode.isFullscreen())
	{
		// The caller works in framebuffer pixels; GLFW sizes the window in
		// screen coordinates.
		int window_width, window_height;
		framebufferToWindowSize(GLContext::detail::getWindow(),
		                        std::max(1, display_mode.getWidth()),
		                        std::max(1, display_mode.getHeight()),
		                        window_width, window_height);
		windowed_width = window_width;
		windowed_height = window_height;
		glfwSetWindowSize(GLContext::detail::getWindow(), windowed_width, windowed_height);
		current_display_mode = DisplayMode(std::max(1, display_mode.getWidth()),
		                                   std::max(1, display_mode.getHeight()));
	}
	else
	{
		current_display_mode = display_mode;
	}
	setFullscreen(display_mode.isFullscreen());
}

DisplayMode getDisplayMode()
{
	return current_display_mode;
}

void setTitle(const jstring &string)
{
	// I guess this gets ignored in favor of the frame title
	//
	(void)string;
}

void setFullscreen(bool fullscreen)
{
	GLFWwindow *window = GLContext::detail::getWindow();

	// No monitor switch needed when already in the requested state. This is
	// the windowed setDisplayMode() path at startup too: running it through
	// glfwSetWindowMonitor anyway recreates the Win32 window styles (which
	// drops the caption buttons until the next user resize) and stomps the
	// centered position with the still-zero windowed_x/windowed_y statics.
	if (fullscreen == (glfwGetWindowMonitor(window) != nullptr))
	{
		refreshDisplayMode(window, fullscreen);
		return;
	}

	// Stash the windowed rect while still windowed, or the fullscreen size
	// would become the "restore" size.
	if (fullscreen && glfwGetWindowMonitor(window) == nullptr)
	{
		glfwGetWindowPos(window, &windowed_x, &windowed_y);
		glfwGetWindowSize(window, &windowed_width, &windowed_height);
	}

	GLFWmonitor *monitor = fullscreen ? glfwGetPrimaryMonitor() : nullptr;
	if (monitor != nullptr)
	{
		// Borderless desktop fullscreen, the GLFW equivalent of
		// SDL_WINDOW_FULLSCREEN_DESKTOP.
		const GLFWvidmode *mode = glfwGetVideoMode(monitor);
		glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
	}
	else
	{
		glfwSetWindowMonitor(window, nullptr, windowed_x, windowed_y,
		                      windowed_width, windowed_height, GLFW_DONT_CARE);
	}

	// Update display mode from the drawable the driver actually gave us.
	refreshDisplayMode(window, fullscreen);
#if defined(MC_WIN32)
	if (pcRenderBackendIsDirect3D9())
	{
		pcD3D9RequestResize();
		pcD3D9ApplyPendingResize();
	}
#endif
	if (pcRenderBackendIsSoftware())
	{
		pcSoftwareRequestResize();
		pcSoftwareApplyPendingResize();
	}
}

bool isCloseRequested()
{
	return close_requested;
}

bool isVisible()
{
	return glfwGetWindowAttrib(GLContext::detail::getWindow(), GLFW_VISIBLE) != 0;
}

bool isActive()
{
	return glfwGetWindowAttrib(GLContext::detail::getWindow(), GLFW_FOCUSED) != 0;
}

bool isMinimized()
{
	return glfwGetWindowAttrib(GLContext::detail::getWindow(), GLFW_ICONIFIED) != 0;
}

void processMessages()
{
	// The event dispatch itself is callback-driven (see pc/lwjgl/GlfwEvents.cpp);
	// polling just pumps the GLFW event queue once per frame.
	glfwPollEvents();

	// Refresh the render size after the event pump: the window manager may
	// have resized the drawable (fullscreen transition, DPI change, user
	// resize) since the last frame. Doing this in fullscreen too is what lets
	// the run loop notice the asynchronous monitor switch.
	GLFWwindow *window = GLContext::detail::getWindow();
	refreshDisplayMode(window, window != nullptr && glfwGetWindowMonitor(window) != nullptr);
#if defined(MC_WIN32)
	if (pcRenderBackendIsDirect3D9())
		pcD3D9ApplyPendingResize();
#endif
	if (pcRenderBackendIsSoftware())
		pcSoftwareApplyPendingResize();
}

void swapBuffers()
{
#if defined(MC_WIN32)
	if (pcRenderBackendIsDirect3D9())
	{
		pcD3D9Present();
		return;
	}
#endif
	if (pcRenderBackendIsSoftware())
	{
		pcSoftwarePresent();
		return;
	}
	glfwSwapBuffers(GLContext::detail::getWindow());
}

void update(bool doProcessMessages)
{
	swapBuffers();
	if (doProcessMessages)
		processMessages();
}

void create()
{
	GLFWwindow *window = GLContext::detail::getWindow();
	glfwShowWindow(window);
	// Latch the real on-screen rect now that the window is visible: the
	// windowed_x/y/width/height statics above still hold their defaults
	// (0,0,854,480), and a later fullscreen->windowed restore must hand
	// back where the window actually is, not the origin.
	glfwGetWindowPos(window, &windowed_x, &windowed_y);
	glfwGetWindowSize(window, &windowed_width, &windowed_height);
	// Center cursor on startup
	int w, h;
	glfwGetWindowSize(window, &w, &h);
	glfwSetCursorPos(window, w / 2.0, h / 2.0);
	// No SDL_StartTextInput equivalent: GLFW delivers character events
	// unconditionally, and the game only ever wanted them flowing.
	refreshDisplayMode(window, glfwGetWindowMonitor(window) != nullptr);
}

int_t getX()
{
	int x;
	glfwGetWindowPos(GLContext::detail::getWindow(), &x, nullptr);
	return x;
}

int_t getY()
{
	int y;
	glfwGetWindowPos(GLContext::detail::getWindow(), nullptr, &y);
	return y;
}

int_t getWidth()
{
	if (pcRenderBackendIsSoftware())
	{
		int width = 0, height = 0;
		if (pcSoftwareGetBackBufferSize(&width, &height) && width > 0)
			return width;
	}
	return current_display_mode.getWidth();
}

int_t getHeight()
{
	if (pcRenderBackendIsSoftware())
	{
		int width = 0, height = 0;
		if (pcSoftwareGetBackBufferSize(&width, &height) && height > 0)
			return height;
	}
	return current_display_mode.getHeight();
}

}
}
