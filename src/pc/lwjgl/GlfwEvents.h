#pragma once

// Desktop-only GLFW event bridge. GLFW is callback-driven rather than
// pump-driven like SDL was, so the window (created in GLContext.cpp) installs
// these callbacks at creation time; they translate GLFW events into the same
// neutral detail::push* queues the console input polls feed.

struct GLFWwindow;

namespace lwjgl
{
namespace detail
{

// Installs all event callbacks on a freshly created window. Must be called
// before the window is shown / any events can arrive.
void installGlfwEventCallbacks(GLFWwindow *window);

// Forgets the last reported cursor position so the next motion event does not
// derive a bogus relative delta from it (after a grab/ungrab or cursor warp).
void resetGlfwMouseOrigin();

// GLFW reports cursor positions and window geometry in screen coordinates,
// while the game renders in framebuffer pixels (they differ on HiDPI desktops
// with display scaling). These convert between the two so input lines up with
// what was drawn.
void windowToFramebuffer(GLFWwindow *window, double x, double y, int &out_x, int &out_y);
void framebufferToWindow(GLFWwindow *window, int x, int y, double &out_x, double &out_y);

}
}
