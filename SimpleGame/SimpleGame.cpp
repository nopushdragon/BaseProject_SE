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
#include <Windows.h>
#include "Renderer.h"
#include "WindowHost.h"
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <limits>
#include <thread>
#include <filesystem>
#include <io.h>

namespace
{
    // A GUI executable must be able to start even when VS's console helper cannot.
    // Preserve inherited pipes/files; an optional diagnostic console is owned by the game.
    class ApplicationConsole
    {
    public:

        ApplicationConsole(int argc, char** argv)
        {
            bool hidden = false;
            for (int i = 1; i < argc; ++i)
            {
                std::string argument(argv[i]);
                hidden = hidden || argument == "--hidden" || argument == "--monitor-test" ||
                         argument == "--title-test" || argument == "--expansion-test";
            }
            bool output = Usable(stdout);
            bool error = Usable(stderr);
            if (!output && !error && !hidden && GetConsoleCP() == 0)
            {
                if (!AttachConsole(ATTACH_PARENT_PROCESS))
                {
                    owned = AllocConsole() != FALSE;
                }
            }
            if (!output)
            {
                Redirect(stdout, L"launcher-output.log");
            }
            if (!error)
            {
                Redirect(stderr, L"launcher-errors.log");
            }
            std::cout.clear();
            std::cerr.clear();
        }

        ~ApplicationConsole()
        {
            std::cout.flush();
            std::cerr.flush();
            if (owned)
            {
                FreeConsole();
            }
        }

        ApplicationConsole(const ApplicationConsole&) = delete;
        ApplicationConsole& operator=(const ApplicationConsole&) = delete;

    private:

        bool owned = false;

        static bool Usable(FILE* stream)
        {
            int descriptor = _fileno(stream);
            if (descriptor < 0)
            {
                return false;
            }
            intptr_t handle = _get_osfhandle(descriptor);
            return handle != -1 && handle != -2 && handle != 0;
        }

        static void Redirect(FILE* stream, const wchar_t* fallback)
        {
            FILE* opened = nullptr;
            if (GetConsoleCP() != 0 && _wfreopen_s(&opened, L"CONOUT$", L"w", stream) == 0)
            {
                return;
            }
            wchar_t executable[MAX_PATH] = {};
            DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
            if (length == 0 || length >= MAX_PATH)
            {
                return;
            }
            auto directory = std::filesystem::path(executable).parent_path() / L"Logs";
            std::error_code error;
            std::filesystem::create_directories(directory, error);
            if (!error)
            {
                _wfreopen_s(&opened, (directory / fallback).c_str(), L"a", stream);
            }
        }
    };

    std::unique_ptr<Renderer> renderer;
    bool runtimeFailed = false;
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;
    Clock::time_point nextTick;

    void Display(WindowHost& window)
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
            window.Present();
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

    void Tick(WindowHost& window)
    {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        renderer->SprintButton(window.Sprint());
        renderer->Update(dt, window.MoveX(), window.MoveZ());
        if (!renderer->IsInitialized())
        {
            runtimeFailed = true;
            window.RequestClose();
            return;
        }
        renderer->UpdateMonitoring();
    }
} // namespace

int main(int argc, char** argv)
{
    ApplicationConsole console(argc, argv);
    bool selfTest = false, gallery = false, hidden = false, postOff = false;
    bool village = false, levelTest = false, playTest = false, campaignTest = false, legacy = false,
         newGame = false, monitorTest = false, windowTest = false, titleTest = false,
         expansionTest = false;
    uint32_t seed = 911;
    std::string capture, performanceCapture;

    unsigned short monitorPort = 8765;
    bool openMonitor = true;
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        if (arg == "--expansion-test")
        {
            expansionTest = true;
            hidden = true;
        }
        else if (arg == "--title-test")
        {
            titleTest = true;
            hidden = true;
        }
        else if (arg == "--window-test")
        {
            windowTest = true;
        }
        else if (arg == "--perf-test" && i + 1 < argc)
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
                   "0..65535] [--no-open-monitor] [--monitor-test] [--window-test] [--title-test] "
                   "[--perf-test output.csv]\n";

            return 2;
        }
    }

    if (monitorTest)
    {
        if (village || selfTest || gallery || levelTest || playTest || legacy || campaignTest ||
            !performanceCapture.empty() || !capture.empty() || windowTest || titleTest ||
            expansionTest || monitorPort == 0)
        {
            std::cerr << "Monitor test requires campaign mode, a port and no other test mode.\n";
            return 2;
        }
        hidden = true;
    }

    WindowHost window;
    if (!window.Initialize(1600,
                           900,
                           village || selfTest || gallery
                               ? "The Last Lantern | Jaeul - rendering prototype"
                               : "The Last Lantern | The Lantern Road",
                           hidden))
    {
        return 1;
    }

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();

    if (err != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 initialization failed\n";

        return 1;
    }

    while (glGetError() != GL_NO_ERROR)
    {
    }

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\nGPU: " << glGetString(GL_RENDERER)
              << "\n";
    bool campaignMode = !(village || selfTest || gallery || levelTest || playTest || legacy);
    if (titleTest &&
        (!campaignMode || campaignTest || monitorTest || windowTest || !performanceCapture.empty()))
    {
        std::cerr << "Title test requires campaign mode and no other test mode.\n";
        return 2;
    }
    bool titleScreen =
        titleTest || (!expansionTest && campaignMode && !campaignTest && !monitorTest &&
                      !windowTest && capture.empty() && performanceCapture.empty());
    renderer = std::make_unique<Renderer>(window.Width(),
                                          window.Height(),
                                          !(village || selfTest || gallery),
                                          seed,
                                          campaignMode,
                                          campaignMode && !campaignTest && !monitorTest &&
                                              !windowTest && !expansionTest && capture.empty() &&
                                              performanceCapture.empty(),
                                          newGame,
                                          titleScreen);

    if (!renderer->IsInitialized())
    {
        window.Bind(nullptr);
        renderer.reset();

        return 1;
    }

    window.Bind(renderer.get());
    if (expansionTest)
    {
        bool ok = renderer->ExpansionTest(
            capture.empty() ? "" : capture.substr(0, capture.find_last_of('.')));
        window.Bind(nullptr);
        renderer.reset();
        return ok ? 0 : 1;
    }
    if (titleTest)
    {
        bool ok = renderer->TitleTest(
            capture.empty() ? "" : capture.substr(0, capture.find_last_of('.')));
        window.Bind(nullptr);
        renderer.reset();
        return ok ? 0 : 1;
    }
    if (!hidden)
    {
        window.Show();
    }

    if (!performanceCapture.empty())
    {
        bool ok = renderer->PerformanceTest(performanceCapture);
        window.Bind(nullptr);
        renderer.reset();
        return ok ? 0 : 1;
    }

    if (selfTest || levelTest || playTest || campaignTest || windowTest || !capture.empty())
    {
        bool ok = !selfTest || (proto::LevelOne::SelfTest() && renderer->SelfTest());
        if (windowTest)
        {
            ok = window.SelfTest() && ok;
        }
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

        window.Bind(nullptr);
        renderer.reset();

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
            window.Poll();
            if (window.ShouldClose())
            {
                break;
            }
            renderer->Update(1.f / 60, 0, 0);
            renderer->UpdateMonitoring();
            std::this_thread::sleep_until(started + std::chrono::microseconds((frame + 1) * 16667));
        }
        window.Bind(nullptr);
        renderer.reset();
        std::cout << "MONITOR TEST COMPLETE: 35 seconds, hidden, no save, normal shutdown\n";
        return 0;
    }

    previous = Clock::now();
    nextTick = previous;
    while (!window.ShouldClose())
    {
        window.Poll();
        if (window.ShouldClose())
        {
            break;
        }
        if (!window.Drawable())
        {
            // Minimized/zero-sized windows do no simulation or GPU work.
            renderer->UpdateMonitoring();
            window.Wait(.1);
            previous = Clock::now();
            nextTick = previous;
            continue;
        }
        auto now = Clock::now();
        if (now < nextTick)
        {
            window.WaitUntil(nextTick);
            continue;
        }
        Tick(window);
        if (window.ShouldClose())
        {
            break;
        }
        Display(window);
        nextTick += std::chrono::microseconds(16667);
        if (nextTick <= Clock::now())
        {
            // A slow frame never triggers a burst of catch-up draws.
            nextTick = Clock::now();
        }
    }
    window.Bind(nullptr);
    renderer.reset();
    return runtimeFailed ? 1 : 0;
}
