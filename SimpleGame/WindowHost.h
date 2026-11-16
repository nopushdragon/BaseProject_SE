#pragma once

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <array>
#include <chrono>

class Renderer;

// The context outlives Renderer: destroy GPU resources before destroying this host.
class WindowHost
{
public:

    WindowHost() = default;
    ~WindowHost();
    WindowHost(const WindowHost&) = delete;
    WindowHost& operator=(const WindowHost&) = delete;

    bool Initialize(int width, int height, const char* title, bool hidden);
    void Bind(Renderer* renderer);
    void Show();
    void Poll();
    void Wait(double seconds);
    void WaitUntil(std::chrono::steady_clock::time_point deadline);
    void Present();
    bool ShouldClose() const;
    void RequestClose();
    bool Drawable() const;
    float MoveX() const;
    float MoveZ() const;
    bool Sprint() const;
    int Width() const;
    int Height() const;
    bool SelfTest();

private:

    GLFWwindow* window = nullptr;
    Renderer* renderer = nullptr;
    std::array<bool, GLFW_KEY_LAST + 1> keys{};
    int framebufferWidth = 0;
    int framebufferHeight = 0;
    bool initialized = false;
    bool resizePending = false;
    bool focused = false;
    bool iconified = false;
    void* frameTimer = nullptr;
    bool timerResolution = false;

    void ResetInput();
    void FlushResize();
    void Pointer(double x, double y);
    static unsigned char CommandKey(int key, int modifiers);
    static WindowHost& Host(GLFWwindow* window);
    static void Key(GLFWwindow* window, int key, int scancode, int action, int modifiers);
    static void Mouse(GLFWwindow* window, int button, int action, int modifiers);
    static void Cursor(GLFWwindow* window, double x, double y);
    static void Scroll(GLFWwindow* window, double horizontal, double vertical);
    static void Framebuffer(GLFWwindow* window, int width, int height);
    static void Focus(GLFWwindow* window, int focused);
    static void Iconify(GLFWwindow* window, int iconified);
    static void Enter(GLFWwindow* window, int entered);
};
