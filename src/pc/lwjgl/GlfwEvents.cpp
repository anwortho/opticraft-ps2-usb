#include "pc/lwjgl/GlfwEvents.h"

#include <cmath>

#include <GLFW/glfw3.h>

#include "pc/lwjgl/Display.h"
#include "pc/lwjgl/GlfwKeymap.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include "pc/render/PcRenderBackend.h"
#if defined(MC_WIN32)
#include "pc/render/d3d9/PcD3D9Context.h"
#endif
#include "pc/render/software/PcSoftwareContext.h"

namespace lwjgl
{
namespace detail
{

namespace
{

// GLFW reports cursor positions only; relative motion is derived
// here from the last reported position.
double mouse_last_x = 0.0;
double mouse_last_y = 0.0;
bool mouse_have_origin = false;

// The ratio between the drawable the game renders into and the window rect the
// window manager reports. 1.0 everywhere except scaled (HiDPI) desktops.
void cursorScale(GLFWwindow *window, double &scale_x, double &scale_y)
{
	int window_width = 0, window_height = 0;
	int render_width = 0, render_height = 0;
	if (window != nullptr)
	{
		glfwGetWindowSize(window, &window_width, &window_height);
		glfwGetFramebufferSize(window, &render_width, &render_height);
	}

	// Software rendering presents its own back buffer. It normally matches
	// the window drawable, but an explicit render-scale override can change
	// that, so map cursor positions through the actual buffer size.
	if (pcRenderBackendIsSoftware())
	{
		int software_width = 0, software_height = 0;
		if (pcSoftwareGetBackBufferSize(&software_width, &software_height) &&
			software_width > 0 && software_height > 0)
		{
			render_width = software_width;
			render_height = software_height;
		}
	}

	scale_x = (window_width > 0 && render_width > 0)
		? static_cast<double>(render_width) / static_cast<double>(window_width)
		: 1.0;
	scale_y = (window_height > 0 && render_height > 0)
		? static_cast<double>(render_height) / static_cast<double>(window_height)
		: 1.0;
}

// GLFW (unlike SDL) does not synthesize key-up events on focus loss, so the
// bridge tracks what is currently held and releases it itself.
bool keys_down[GLFW_KEY_LAST + 1] = {};
bool buttons_down[GLFW_MOUSE_BUTTON_LAST + 1] = {};

void releaseAllHeldInput(GLFWwindow *window)
{
	for (int key = 0; key <= GLFW_KEY_LAST; key++)
	{
		if (!keys_down[key])
			continue;
		keys_down[key] = false;
		const int lwjgl_key = Keyboard::detail::glfwKeyToLWJGL(key);
		if (lwjgl_key != Keyboard::KEY_NONE)
			Keyboard::detail::pushKey(lwjgl_key, false, false);
	}

	for (int button = 0; button <= GLFW_MOUSE_BUTTON_LAST; button++)
	{
		if (!buttons_down[button])
			continue;
		buttons_down[button] = false;
		double x = 0.0, y = 0.0;
		glfwGetCursorPos(window, &x, &y);
		int framebuffer_x = 0, framebuffer_y = 0;
		windowToFramebuffer(window, x, y, framebuffer_x, framebuffer_y);
		Mouse::detail::pushButton(button, false, framebuffer_x, framebuffer_y);
	}

	resetGlfwMouseOrigin();
}

}

void resetGlfwMouseOrigin()
{
	mouse_have_origin = false;
}

void windowToFramebuffer(GLFWwindow *window, double x, double y, int &out_x, int &out_y)
{
	double scale_x, scale_y;
	cursorScale(window, scale_x, scale_y);
	out_x = static_cast<int>(std::lround(x * scale_x));
	out_y = static_cast<int>(std::lround(y * scale_y));
}

void framebufferToWindow(GLFWwindow *window, int x, int y, double &out_x, double &out_y)
{
	double scale_x, scale_y;
	cursorScale(window, scale_x, scale_y);
	out_x = x / scale_x;
	out_y = y / scale_y;
}

void installGlfwEventCallbacks(GLFWwindow *window)
{
	glfwSetWindowCloseCallback(window, [](GLFWwindow *w)
	{
		// Latch the request and veto the close: the game owns the shutdown
		// path (isCloseRequested -> Minecraft shutdown -> window destroyed in
		// ~GLContext), exactly like the old SDL_QUIT handling.
		Display::detail::requestClose();
		glfwSetWindowShouldClose(w, GLFW_FALSE);
	});

	glfwSetKeyCallback(window, [](GLFWwindow *, int key, int, int action, int mods)
	{
		if (key < 0 || key > GLFW_KEY_LAST)
			return;
		const int lwjgl_key = Keyboard::detail::glfwKeyToLWJGL(key);
		if (lwjgl_key == Keyboard::KEY_NONE)
			return;

		const bool down = action != GLFW_RELEASE;
		const bool repeat = action == GLFW_REPEAT;
		keys_down[key] = down;
		int modifiers = 0;
		if (mods & GLFW_MOD_CONTROL) modifiers |= Keyboard::EVENT_MOD_CONTROL;
		if (mods & GLFW_MOD_SHIFT) modifiers |= Keyboard::EVENT_MOD_SHIFT;
		if (mods & GLFW_MOD_ALT) modifiers |= Keyboard::EVENT_MOD_ALT;
		if (mods & GLFW_MOD_SUPER) modifiers |= Keyboard::EVENT_MOD_SUPER;
		Keyboard::detail::pushKey(lwjgl_key, down, repeat, modifiers);
	});

	glfwSetCharCallback(window, [](GLFWwindow *, unsigned int codepoint)
	{
		// GLFW hands out codepoints directly, so the old UTF-8 -> UTF-32
		// conversion the SDL text-input path needed is gone.
		Keyboard::detail::pushChar(static_cast<int>(codepoint));
	});

	glfwSetCursorPosCallback(window, [](GLFWwindow *w, double x, double y)
	{
		if (!mouse_have_origin)
		{
			// First event after creation / a warp: position without motion.
			mouse_last_x = x;
			mouse_last_y = y;
			mouse_have_origin = true;
			return;
		}

		// Deltas stay in window units: they drive camera sensitivity, which
		// should not change when the drawable is scaled. Only the absolute
		// position is converted, because the GUI maps it against the
		// framebuffer-sized display dimensions.
		const int xrel = static_cast<int>(x) - static_cast<int>(mouse_last_x);
		const int yrel = static_cast<int>(y) - static_cast<int>(mouse_last_y);
		mouse_last_x = x;
		mouse_last_y = y;
		int framebuffer_x = 0, framebuffer_y = 0;
		windowToFramebuffer(w, x, y, framebuffer_x, framebuffer_y);
		Mouse::detail::pushMotion(framebuffer_x, framebuffer_y, xrel, yrel);
	});

	glfwSetMouseButtonCallback(window, [](GLFWwindow *w, int button, int action, int)
	{
		if (button < 0 || button > GLFW_MOUSE_BUTTON_LAST)
			return;

		double x = 0.0, y = 0.0;
		glfwGetCursorPos(w, &x, &y);
		const bool down = action != GLFW_RELEASE;
		buttons_down[button] = down;
		// GLFW numbers the first three buttons left/right/middle, which is
		// already the LWJGL order — no translation needed.
		int framebuffer_x = 0, framebuffer_y = 0;
		windowToFramebuffer(w, x, y, framebuffer_x, framebuffer_y);
		Mouse::detail::pushButton(button, down, framebuffer_x, framebuffer_y);
	});

	glfwSetScrollCallback(window, [](GLFWwindow *w, double, double yoffset)
	{
		double x = 0.0, y = 0.0;
		glfwGetCursorPos(w, &x, &y);
		// Truncation mirrors the notch-granular wheel the game expects; the
		// few URLs and GUIs that read the wheel only ever compare against
		// +/-1. Sub-notch trackpad motion is dropped, like a notched wheel.
		int framebuffer_x = 0, framebuffer_y = 0;
		windowToFramebuffer(w, x, y, framebuffer_x, framebuffer_y);
		Mouse::detail::pushWheel(static_cast<int>(yoffset), framebuffer_x, framebuffer_y);
	});

	glfwSetWindowFocusCallback(window, [](GLFWwindow *w, int focused)
	{
		if (focused != GLFW_FALSE)
			return;
		// Alt-tab while holding W must not leave the key stuck: SDL released
		// every held key/button on focus loss, GLFW leaves that to us.
		releaseAllHeldInput(w);
	});

	glfwSetFramebufferSizeCallback(window, [](GLFWwindow *, int, int)
	{
#if defined(MC_WIN32)
		if (pcRenderBackendIsDirect3D9())
			pcD3D9RequestResize();
#endif
		if (pcRenderBackendIsSoftware())
			pcSoftwareRequestResize();
	});
}

}
}
