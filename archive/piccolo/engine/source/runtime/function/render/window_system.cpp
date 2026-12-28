#include "runtime/function/render/window_system.h"

#include "runtime/core/base/macro.h"

namespace Piccolo
{
    WindowSystem::~WindowSystem()
    {
        glfwDestroyWindow(m_window);
        glfwTerminate();
    }

    void WindowSystem::initialize(WindowCreateInfo create_info)
    {
        m_hidden = create_info.hidden;
#ifdef __APPLE__
        glfwInitHint(GLFW_COCOA_MENUBAR, !m_hidden);
#endif
        // Use the engine's linked loader even when the SDK isn't on the system search path.
        glfwInitVulkanLoader(vkGetInstanceProcAddr);
        if (!glfwInit())
        {
            LOG_FATAL(__FUNCTION__, "failed to initialize GLFW");
            return;
        }

        m_width  = create_info.width;
        m_height = create_info.height;

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        if (m_hidden)
        {
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
            glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        }
#ifdef __APPLE__
        // Let the Metal surface receive its first complete scene before it becomes visible.
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
#endif
        m_window = glfwCreateWindow(create_info.width, create_info.height, create_info.title, nullptr, nullptr);
#ifdef __APPLE__
        if (!m_hidden) glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
#endif
        if (!m_window)
        {
            LOG_FATAL(__FUNCTION__, "failed to create window");
            glfwTerminate();
            return;
        }

        // Setup input callbacks
        glfwSetWindowUserPointer(m_window, this);
        glfwSetKeyCallback(m_window, keyCallback);
        glfwSetCharCallback(m_window, charCallback);
        glfwSetCharModsCallback(m_window, charModsCallback);
        glfwSetMouseButtonCallback(m_window, mouseButtonCallback);
        glfwSetCursorPosCallback(m_window, cursorPosCallback);
        glfwSetCursorEnterCallback(m_window, cursorEnterCallback);
        glfwSetScrollCallback(m_window, scrollCallback);
        glfwSetDropCallback(m_window, dropCallback);
        glfwSetWindowSizeCallback(m_window, windowSizeCallback);
        glfwSetWindowCloseCallback(m_window, windowCloseCallback);

        glfwSetInputMode(m_window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
    }

    void WindowSystem::pollEvents() const { glfwPollEvents(); }

    bool WindowSystem::shouldClose() const { return glfwWindowShouldClose(m_window); }

    void WindowSystem::cancelClose()
    {
        glfwSetWindowShouldClose(m_window, GLFW_FALSE);
        // Restoring a maximized (not minimized) window would unmaximize it.
        if (glfwGetWindowAttrib(m_window, GLFW_ICONIFIED))
            glfwRestoreWindow(m_window);
    }

    void WindowSystem::setTitle(const char* title) { glfwSetWindowTitle(m_window, title); }

    GLFWwindow* WindowSystem::getWindow() const { return m_window; }

    std::array<int, 2> WindowSystem::getWindowSize() const { return std::array<int, 2>({m_width, m_height}); }

    void WindowSystem::setFocusMode(bool mode)
    {
        if (m_is_focus_mode == mode)
            return;
        m_is_focus_mode = mode;
        if (!m_hidden)
            glfwSetInputMode(m_window, GLFW_CURSOR, m_is_focus_mode ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        onReset();
    }
} // namespace Piccolo
