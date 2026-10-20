/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can
 * redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This
 * program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "Dependencies/freeglut.h"
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <limits>
#include <thread>
#include <Windows.h>

namespace
{
    std::unique_ptr<Renderer> renderer;
    bool keys[256] = {};
    bool arrows[4] = {};
    bool runtimeFailed = false;
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;
    Clock::time_point nextTick;

    void Display()
    {
        if (renderer && renderer->IsInitialized())
        {
            static auto sampleStart = Clock::now();
            static uint64_t frames = 0;
            static uint64_t totalDraws = 0;
            static uint64_t minDraws = std::numeric_limits<uint64_t>::max();
            static uint64_t maxDraws = 0;

            static auto lastPresented = Clock::now();
            static std::vector<double> intervals;
            renderer->Draw();
            auto swapStarted = Clock::now();
            glutSwapBuffers();
            auto presented = Clock::now();
            double interval =
                std::chrono::duration<double, std::milli>(presented - lastPresented).count();
            renderer->MonitorPresentedFrame(
                interval,
                std::chrono::duration<double, std::milli>(presented - swapStarted).count());
            intervals.push_back(interval);
            lastPresented = presented;

            const auto now = Clock::now();
            const auto draws = renderer->DrawCalls();
            ++frames;
            totalDraws += draws;
            minDraws = (std::min)(minDraws, draws);
            maxDraws = (std::max)(maxDraws, draws);
            const double elapsed = std::chrono::duration<double>(now - sampleStart).count();

            if (elapsed >= 1.0)
            {
                // Presentation intervals include update, timer and swap waits, not just CPU
                // rendering.
                std::ostringstream log;
                log << std::fixed << std::setprecision(1) << "[PERF] FPS=" << frames / elapsed
                    << " | frame_ms=" << elapsed * 1000.0 / frames << " | glDraw/frame=" << draws
                    << " (avg=" << double(totalDraws) / frames << ", min=" << minDraws
                    << ", max=" << maxDraws << ")";
                std::sort(intervals.begin(), intervals.end());
                log << " | frame_p95_ms=" << intervals[size_t((intervals.size() - 1) * .95)]
                    << " | frame_max_ms=" << intervals.back();
                renderer->LogPerformance(log.str());
                intervals.clear();
                sampleStart = now;
                frames = totalDraws = maxDraws = 0;
                minDraws = std::numeric_limits<uint64_t>::max();
            }
        }
    }

    void Tick(int)
    {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;

        if (renderer)
        {
            if (GetForegroundWindow() != GetActiveWindow())
            {
                std::fill(std::begin(keys), std::end(keys), false);
                std::fill(std::begin(arrows), std::end(arrows), false);
                renderer->CancelInput();
            }
            renderer->SprintButton((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 &&
                                   GetForegroundWindow() == GetActiveWindow());
            renderer->Update(dt,
                             float(keys['d'] || arrows[1]) - float(keys['a'] || arrows[0]),
                             float(keys['s'] || arrows[3]) - float(keys['w'] || arrows[2]));
        }

        if (renderer && !renderer->IsInitialized())
        {
            runtimeFailed = true;
            glutLeaveMainLoop();

            return;
        }

        if (renderer)
        {
            renderer->UpdateMonitoring();
        }
        glutPostRedisplay();
        // Schedule against a fixed presentation cadence; simulation work must not add to 16ms.
        nextTick += std::chrono::microseconds(16667);
        const auto finished = Clock::now();
        if (nextTick <= finished)
        {
            nextTick = finished + std::chrono::milliseconds(1);
        }
        auto delay = std::chrono::duration<double, std::milli>(nextTick - finished).count();
        glutTimerFunc(static_cast<unsigned int>(std::max(1.0, std::ceil(delay))), Tick, 0);
    }

    void Resize(int w, int h)
    {
        if (renderer)
        {
            renderer->Resize(w, h);
        }
    }

    void Key(unsigned char key, int, int)
    {
        key = static_cast<unsigned char>(std::tolower(key));

        if (key == 27)
        {
            glutLeaveMainLoop();

            return;
        }

        if (!keys[key] && renderer)
        {
            renderer->Command(key);
        }

        keys[key] = true;
    }

    void KeyUp(unsigned char key, int, int)
    {
        keys[static_cast<unsigned char>(std::tolower(key))] = false;
    }

    void Arrow(int key, int, int)
    {
        if (key == GLUT_KEY_LEFT)
        {
            arrows[0] = true;
        }

        if (key == GLUT_KEY_RIGHT)
        {
            arrows[1] = true;
        }

        if (key == GLUT_KEY_UP)
        {
            arrows[2] = true;
        }

        if (key == GLUT_KEY_DOWN)
        {
            arrows[3] = true;
        }
    }

    void ArrowUp(int key, int, int)
    {
        if (key == GLUT_KEY_LEFT)
        {
            arrows[0] = false;
        }

        if (key == GLUT_KEY_RIGHT)
        {
            arrows[1] = false;
        }

        if (key == GLUT_KEY_UP)
        {
            arrows[2] = false;
        }

        if (key == GLUT_KEY_DOWN)
        {
            arrows[3] = false;
        }
    }

    void Close()
    {
        if (renderer)
        {
            renderer->Shutdown();
        }
    }

    void Entry(int state)
    {
        if (state == GLUT_LEFT)
        {
            if (renderer)
            {
                renderer->CancelInput();
            }
            for (auto& k : keys)
            {
                k = false;
            }

            for (auto& k : arrows)
            {
                k = false;
            }
        }
    }
} // namespace

int main(int argc, char** argv)
{
    bool selfTest = false, gallery = false, hidden = false, postOff = false;
    bool village = false, levelTest = false, playTest = false, campaignTest = false, legacy = false,
         newGame = false, monitorTest = false;
    uint32_t seed = 911;
    std::string capture, performanceCapture;

    unsigned short monitorPort = 8765;
    bool openMonitor = true;
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        if (arg == "--perf-test" && i + 1 < argc)
        {
            performanceCapture = argv[++i];
        }
        else if (arg == "--campaign-test")
        {
            campaignTest = true;
        }
        else if (arg == "--monitor-test")
        {
            monitorTest = true;
        }
        else if (arg == "--legacy-level")
        {
            legacy = true;
        }
        else if (arg == "--new-game")
        {
            newGame = true;
        }
        else if (arg == "--self-test")
        {
            selfTest = true;
        }
        else if (arg == "--playtest")
        {
            playTest = true;
        }
        else if (arg == "--village")
        {
            village = true;
        }
        else if (arg == "--level-test")
        {
            levelTest = true;
        }
        else if (arg == "--no-open-monitor")
        {
            openMonitor = false;
        }
        else if (arg == "--monitor-port" && i + 1 < argc)
        {
            try
            {
                std::string value = argv[++i];
                size_t used = 0;
                auto parsed = std::stoul(value, &used);
                if (value.empty() || value[0] == '-' || used != value.size() || parsed > 65535)
                {
                    throw std::invalid_argument("port");
                }
                monitorPort = static_cast<unsigned short>(parsed);
            }
            catch (...)
            {
                std::cerr << "Monitor port must be 0..65535 (0 disables it).\n";
                return 2;
            }
        }
        else if (arg == "--seed" && i + 1 < argc)
        {
            try
            {
                std::string value = argv[++i];
                size_t used = 0;
                auto parsed = std::stoull(value, &used);
                if (value.empty() || value[0] == '-' || used != value.size() || parsed > UINT32_MAX)
                {
                    throw std::invalid_argument("seed");
                }
                seed = uint32_t(parsed);
            }
            catch (const std::exception&)
            {
                std::cerr << "Seed must be an unsigned 32-bit integer.\n";
                return 2;
            }
        }
        else if (arg == "--gallery")
        {
            gallery = true;
        }
        else if (arg == "--hidden")
        {
            hidden = true;
        }
        else if (arg == "--post-off")
        {
            postOff = true;
        }
        else if (arg == "--capture" && i + 1 < argc)
        {
            capture = argv[++i];
        }
        else
        {
            std::cerr
                << "Usage: SimpleGame [--self-test] [--capture file.bmp] [--gallery] "
                   "[--hidden] [--post-off] [--village] [--level-test] [--playtest] [--seed "
                   "number] [--campaign-test] [--legacy-level] [--new-game] [--monitor-port "
                   "0..65535] [--no-open-monitor] [--monitor-test] [--perf-test output.csv]\n";

            return 2;
        }
    }

    if (monitorTest)
    {
        if (village || selfTest || gallery || levelTest || playTest || legacy || campaignTest ||
            !performanceCapture.empty() || !capture.empty() || monitorPort == 0)
        {
            std::cerr << "Monitor test requires campaign mode, a port and no other test mode.\n";
            return 2;
        }
        hidden = true;
    }

    // Only pass the executable name to GLUT; the application owns its CLI options.
    int glutArgc = 1;
    glutInit(&glutArgc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(1600, 900);
    glutInitWindowPosition(hidden ? -32000 : 80, hidden ? -32000 : 60);
    int window = glutCreateWindow(village || selfTest || gallery
                                      ? "The Last Lantern | Jaeul - rendering prototype"
                                      : "The Last Lantern | The Lantern Road");

    if (hidden)
    {
        glutHideWindow();
    }

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();

    if (err != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 initialization failed\n";
        glutDestroyWindow(window);

        return 1;
    }

    while (glGetError() != GL_NO_ERROR)
    {
    }

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\nGPU: " << glGetString(GL_RENDERER)
              << "\n";
    bool campaignMode = !(village || selfTest || gallery || levelTest || playTest || legacy);
    renderer = std::make_unique<Renderer>(1600,
                                          900,
                                          !(village || selfTest || gallery),
                                          seed,
                                          campaignMode,
                                          campaignMode && !campaignTest && !monitorTest &&
                                              capture.empty() && performanceCapture.empty(),
                                          newGame);

    if (!renderer->IsInitialized())
    {
        renderer.reset();
        glutDestroyWindow(window);

        return 1;
    }

    if (!hidden)
    {
        glutShowWindow();
    }

    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    if (!performanceCapture.empty())
    {
        bool ok = renderer->PerformanceTest(performanceCapture);
        renderer.reset();
        glutDestroyWindow(window);
        return ok ? 0 : 1;
    }

    if (selfTest || levelTest || playTest || campaignTest || !capture.empty())
    {
        bool ok = !selfTest || (proto::LevelOne::SelfTest() && renderer->SelfTest());
        if (campaignTest)
        {
            ok = renderer->CampaignTest(
                     capture.empty() ? "" : capture.substr(0, capture.find_last_of('.'))) &&
                 ok;
        }
        if (levelTest)
        {
            ok = renderer->LevelTest() && ok;
        }

        if (playTest)
        {
            ok = renderer->PlayTest(
                     capture.empty() ? "" : capture.substr(0, capture.find_last_of('.'))) &&
                 ok;
        }
        if (postOff)
        {
            renderer->SetPostComparison(false);
        }

        if (gallery)
        {
            renderer->Command('g');
        }

        renderer->Update(.016f, 0, 0);
        renderer->Draw();
        glFinish();

        if (!capture.empty())
        {
            ok = renderer->Capture(capture) && ok;
            std::cout << "Capture: " << capture << "\n";
        }

        if (selfTest || levelTest)
        {
            ok = renderer->ShutdownTest() && ok;
        }

        renderer.reset();
        glutDestroyWindow(window);

        return ok ? 0 : 1;
    }

    if (postOff)
    {
        renderer->SetPostComparison(false);
    }

    renderer->StartMonitoring(monitorPort, openMonitor && !hidden);

    if (monitorTest)
    {
        // External HTTP checks get a bounded, save-isolated server. RAII shuts it down normally.
        const auto started = std::chrono::steady_clock::now();
        for (int frame = 0; frame < 2100; ++frame)
        {
            renderer->Update(1.f / 60, 0, 0);
            renderer->UpdateMonitoring();
            std::this_thread::sleep_until(started + std::chrono::microseconds((frame + 1) * 16667));
        }
        renderer.reset();
        glutDestroyWindow(window);
        std::cout << "MONITOR TEST COMPLETE: 35 seconds, hidden, no save, normal shutdown\n";
        return 0;
    }

    glutMouseFunc(
        [](int button, int state, int x, int y)
        {
            if (renderer)
            {
                renderer->Pointer(x, y);
                if (button == GLUT_LEFT_BUTTON)
                {
                    renderer->AttackButton(state == GLUT_DOWN);
                }
                if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN)
                {
                    renderer->Command('e');
                }
            }
        });
    glutMotionFunc(
        [](int x, int y)
        {
            if (renderer)
            {
                renderer->Pointer(x, y);
            }
        });
    glutPassiveMotionFunc(
        [](int x, int y)
        {
            if (renderer)
            {
                renderer->Pointer(x, y);
            }
        });
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(Key);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(Arrow);
    glutSpecialUpFunc(ArrowUp);
    glutCloseFunc(Close);
    glutEntryFunc(Entry);
    glutIgnoreKeyRepeat(1);
    previous = Clock::now();
    nextTick = previous;
    glutTimerFunc(0, Tick, 0);
    glutMainLoop();
    renderer.reset();

    return runtimeFailed ? 1 : 0;
}
