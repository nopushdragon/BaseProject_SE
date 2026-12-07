#include "stdafx.h"
#include <Windows.h>
#include "Renderer.h"
#include "WindowHost.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

WindowHost::~WindowHost()
{
    if (frameTimer)
    {
        CloseHandle(frameTimer);
    }
    if (timerResolution)
    {
        timeEndPeriod(1);
    }
    if (window)
    {
        glfwDestroyWindow(window);
    }
    if (initialized)
    {
        glfwTerminate();
    }
}

bool WindowHost::Initialize(int width, int height, const char* title, bool hidden)
{
    glfwSetErrorCallback(
        [](int code, const char* text)
        {
            std::cerr << "[GLFW] error=" << code << " " << text << '\n';
        });
    if (!glfwInit())
    {
        return false;
    }
    initialized = true;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, hidden ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_ALPHA_BITS, 8);
    glfwWindowHint(GLFW_SAMPLES, 0);
    window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!window)
    {
        return false;
    }
    glfwMakeContextCurrent(window);
    // One explicit 60 Hz CPU cadence. Do not also block every swap on VSync.
    glfwSwapInterval(0);
    frameTimer = CreateWaitableTimerExW(
        nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const char* timerMode = "high_resolution_waitable";
    if (!frameTimer)
    {
        // Older Windows versions do not support the high resolution timer flag.
        frameTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        timerResolution = timeBeginPeriod(1) == TIMERR_NOERROR;
        timerMode = frameTimer ? "waitable_1ms_fallback" : "event_timeout_fallback";
    }
    glfwSetWindowPos(window, hidden ? -32000 : 80, hidden ? -32000 : 60);
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
    glfwSetWindowUserPointer(window, this);
    glfwSetKeyCallback(window, Key);
    glfwSetMouseButtonCallback(window, Mouse);
    glfwSetCursorPosCallback(window, Cursor);
    glfwSetScrollCallback(window, Scroll);
    glfwSetFramebufferSizeCallback(window, Framebuffer);
    glfwSetWindowFocusCallback(window, Focus);
    glfwSetWindowIconifyCallback(window, Iconify);
    glfwSetCursorEnterCallback(window, Enter);
    glfwSetWindowCloseCallback(window,
                               [](GLFWwindow* w)
                               {
                                   Host(w).ResetInput();
                               });
    std::cout << "[WINDOW] GLFW=" << glfwGetVersionString() << " framebuffer=" << framebufferWidth
              << 'x' << framebufferHeight << " swap_interval=0 target_hz=60 timer=" << timerMode
              << '\n';
    return true;
}

void WindowHost::Bind(Renderer* value)
{
    renderer = value;
    resizePending = true;
    FlushResize();
}

void WindowHost::Show()
{
    glfwShowWindow(window);
}

void WindowHost::Poll()
{
    glfwPollEvents();
    FlushResize();
}

void WindowHost::Wait(double seconds)
{
    if (seconds > 0)
    {
        glfwWaitEventsTimeout(seconds);
        FlushResize();
    }
}

void WindowHost::Present()
{
    glfwSwapBuffers(window);
}

void WindowHost::WaitUntil(std::chrono::steady_clock::time_point deadline)
{
    auto remaining = deadline - std::chrono::steady_clock::now();
    if (remaining <= std::chrono::steady_clock::duration::zero())
    {
        return;
    }
    LARGE_INTEGER due;
    due.QuadPart =
        -(std::max)(1LL,
                    static_cast<long long>(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(remaining).count() /
                        100));
    if (frameTimer && SetWaitableTimer(frameTimer, &due, 0, nullptr, nullptr, FALSE))
    {
        HANDLE timer = frameTimer;
        // Input can wake the wait, but only the deadline starts another simulation frame.
        MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        Poll();
    }
    else
    {
        Wait((std::max)(.001, std::chrono::duration<double>(remaining).count()));
    }
}

bool WindowHost::ShouldClose() const
{
    return glfwWindowShouldClose(window) == GLFW_TRUE;
}

void WindowHost::RequestClose()
{
    glfwSetWindowShouldClose(window, GLFW_TRUE);
}

bool WindowHost::Drawable() const
{
    return !iconified && framebufferWidth > 0 && framebufferHeight > 0;
}

float WindowHost::MoveX() const
{
    return float(keys[GLFW_KEY_D] || keys[GLFW_KEY_RIGHT]) -
           float(keys[GLFW_KEY_A] || keys[GLFW_KEY_LEFT]);
}

float WindowHost::MoveZ() const
{
    return float(keys[GLFW_KEY_S] || keys[GLFW_KEY_DOWN]) -
           float(keys[GLFW_KEY_W] || keys[GLFW_KEY_UP]);
}

bool WindowHost::Sprint() const
{
    return focused && (keys[GLFW_KEY_LEFT_SHIFT] || keys[GLFW_KEY_RIGHT_SHIFT]);
}

int WindowHost::Width() const
{
    return framebufferWidth;
}

int WindowHost::Height() const
{
    return framebufferHeight;
}

void WindowHost::ResetInput()
{
    keys.fill(false);
    if (renderer)
    {
        renderer->CancelInput();
    }
}

void WindowHost::FlushResize()
{
    if (resizePending && renderer && Drawable())
    {
        renderer->Resize(framebufferWidth, framebufferHeight);
        resizePending = false;
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        Pointer(x, y);
    }
}

void WindowHost::Pointer(double x, double y)
{
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    if (renderer && width > 0 && height > 0 && Drawable())
    {
        // GLFW cursor coordinates are logical window units; UI and aiming use pixels.
        renderer->Pointer(int(std::lround(x * framebufferWidth / width)),
                          int(std::lround(y * framebufferHeight / height)));
    }
}

unsigned char WindowHost::CommandKey(int key, int modifiers)
{
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
    {
        return static_cast<unsigned char>('a' + key - GLFW_KEY_A);
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
    {
        return static_cast<unsigned char>('0' + key - GLFW_KEY_0);
    }
    switch (key)
    {
        case GLFW_KEY_SPACE:
            return ' ';
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            return '\r';
        case GLFW_KEY_TAB:
            return '\t';
        case GLFW_KEY_LEFT_BRACKET:
            return '[';
        case GLFW_KEY_RIGHT_BRACKET:
            return ']';
        case GLFW_KEY_EQUAL:
            return modifiers & GLFW_MOD_SHIFT ? '+' : '=';
        case GLFW_KEY_KP_ADD:
            return '+';
        case GLFW_KEY_MINUS:
        case GLFW_KEY_KP_SUBTRACT:
            return '-';
        default:
            return 0;
    }
}

WindowHost& WindowHost::Host(GLFWwindow* value)
{
    return *static_cast<WindowHost*>(glfwGetWindowUserPointer(value));
}

void WindowHost::Key(GLFWwindow* window, int key, int, int action, int modifiers)
{
    auto& host = Host(window);
    if (key < 0 || key > GLFW_KEY_LAST || action == GLFW_REPEAT)
    {
        return;
    }
    bool down = action == GLFW_PRESS;
    bool pressed = down && !host.keys[key];
    host.keys[key] = down;
    if (pressed && key == GLFW_KEY_ESCAPE)
    {
        if (!host.renderer || !host.renderer->CancelTitleDialog())
        {
            host.RequestClose();
        }
    }
    else if (pressed && host.renderer)
    {
        unsigned char command = CommandKey(key, modifiers);
        if (command)
        {
            bool wasTitle = host.renderer->OnTitleScreen();
            host.renderer->Command(command);
            if (wasTitle && !host.renderer->OnTitleScreen())
            {
                host.ResetInput();
            }
        }
    }
}

void WindowHost::Mouse(GLFWwindow* window, int button, int action, int)
{
    auto& host = Host(window);
    if (host.renderer)
    {
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        host.Pointer(x, y);
        if (button == GLFW_MOUSE_BUTTON_LEFT)
        {
            bool wasTitle = host.renderer->OnTitleScreen();
            host.renderer->AttackButton(action == GLFW_PRESS);
            if (wasTitle && !host.renderer->OnTitleScreen())
            {
                host.ResetInput();
            }
        }
        if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS)
        {
            host.renderer->Command('e');
        }
    }
}

void WindowHost::Cursor(GLFWwindow* window, double x, double y)
{
    Host(window).Pointer(x, y);
}

void WindowHost::Scroll(GLFWwindow* window, double, double vertical)
{
    if (auto* renderer = Host(window).renderer)
    {
        renderer->Zoom(vertical);
    }
}

void WindowHost::Framebuffer(GLFWwindow* window, int width, int height)
{
    auto& host = Host(window);
    host.framebufferWidth = width;
    host.framebufferHeight = height;
    host.resizePending = true;
}

void WindowHost::Focus(GLFWwindow* window, int value)
{
    auto& host = Host(window);
    host.focused = value == GLFW_TRUE;
    if (!host.focused)
    {
        host.ResetInput();
    }
}

void WindowHost::Iconify(GLFWwindow* window, int value)
{
    auto& host = Host(window);
    host.iconified = value == GLFW_TRUE;
    if (host.iconified)
    {
        host.ResetInput();
    }
}

void WindowHost::Enter(GLFWwindow* window, int entered)
{
    if (!entered)
    {
        Host(window).ResetInput();
    }
}

bool WindowHost::SelfTest()
{
    bool ok = glfwGetCurrentContext() == window && Drawable();
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    glfwSetWindowSize(window, 801, 601);
    Poll();
    int fw, fh;
    glfwGetFramebufferSize(window, &fw, &fh);
    ok = ok && Width() == fw && Height() == fh && fw > 0 && fh > 0;
    glfwSetWindowSize(window, width, height);
    Poll();
    Focus(window, GLFW_TRUE);
    Key(window, GLFW_KEY_W, 0, GLFW_PRESS, 0);
    Key(window, GLFW_KEY_LEFT_SHIFT, 0, GLFW_PRESS, 0);
    ok = ok && MoveZ() == -1 && Sprint();
    Key(window, GLFW_KEY_W, 0, GLFW_REPEAT, 0);
    Key(window, GLFW_KEY_LEFT_SHIFT, 0, GLFW_RELEASE, 0);
    Key(window, GLFW_KEY_RIGHT_SHIFT, 0, GLFW_PRESS, 0);
    ok = ok && MoveZ() == -1 && Sprint();
    Focus(window, GLFW_FALSE);
    ok = ok && MoveZ() == 0 && !Sprint();
    Key(window, GLFW_KEY_D, 0, GLFW_PRESS, 0);
    Enter(window, GLFW_FALSE);
    ok = ok && MoveX() == 0;
    Key(window, GLFW_KEY_LEFT, 0, GLFW_PRESS, 0);
    ok = ok && MoveX() == -1;
    Iconify(window, GLFW_TRUE);
    ok = ok && !Drawable() && MoveX() == 0;
    Iconify(window, GLFW_FALSE);
    Framebuffer(window, 0, 0);
    ok = ok && !Drawable();
    glfwGetFramebufferSize(window, &fw, &fh);
    Framebuffer(window, fw, fh);
    FlushResize();
    ok = ok && Drawable() && CommandKey(GLFW_KEY_ENTER, 0) == '\r' &&
         CommandKey(GLFW_KEY_EQUAL, GLFW_MOD_SHIFT) == '+' &&
         CommandKey(GLFW_KEY_LEFT_BRACKET, 0) == '[';
    Key(window, GLFW_KEY_ESCAPE, 0, GLFW_PRESS, 0);
    ok = ok && ShouldClose();
    glfwSetWindowShouldClose(window, GLFW_FALSE);
    ResetInput();
    std::cout << "GLFW WINDOW TEST " << (ok ? "PASS" : "FAIL")
              << ": real framebuffer resize, key/repeat, both shifts, focus/cursor loss, "
                 "zero framebuffer, iconify/restore, commands, close flag\n";
    return ok && glGetError() == GL_NO_ERROR;
}
