// Run from an MSVC developer prompt. Only this test's child process is debugged.
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <iostream>
#include <string>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: test-debug-launch game.exe child-output.log\n";
        return 2;
    }
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE log = CreateFileW(argv[2],
                             GENERIC_WRITE,
                             FILE_SHARE_READ,
                             &security,
                             CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL,
                             nullptr);
    HANDLE input = CreateFileW(L"NUL",
                               GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &security,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL,
                               nullptr);
    if (log == INVALID_HANDLE_VALUE || input == INVALID_HANDLE_VALUE)
    {
        std::cerr << "Cannot create test output/input\n";
        if (log != INVALID_HANDLE_VALUE)
        {
            CloseHandle(log);
        }
        if (input != INVALID_HANDLE_VALUE)
        {
            CloseHandle(input);
        }
        return 1;
    }
    std::wstring command = L"\"" + std::wstring(argv[1]) +
                           L"\" --hidden --window-test --no-open-monitor --monitor-port 0";
    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    startup.wShowWindow = SW_HIDE;
    startup.hStdInput = input;
    startup.hStdOutput = startup.hStdError = log;
    PROCESS_INFORMATION process{};
    BOOL created = CreateProcessW(argv[1],
                                  command.data(),
                                  nullptr,
                                  nullptr,
                                  TRUE,
                                  DEBUG_ONLY_THIS_PROCESS | CREATE_NO_WINDOW,
                                  nullptr,
                                  nullptr,
                                  &startup,
                                  &process);
    CloseHandle(log);
    CloseHandle(input);
    if (!created)
    {
        std::cerr << "Debug launch failed: " << GetLastError() << '\n';
        return 1;
    }
    DWORD exitCode = 1;
    bool exited = false;
    bool initialBreakpoint = false;
    bool wowBreakpoint = false;
    auto started = GetTickCount64();
    while (!exited && GetTickCount64() - started < 90000)
    {
        DEBUG_EVENT event{};
        if (!WaitForDebugEvent(&event, 1000))
        {
            if (GetLastError() == ERROR_SEM_TIMEOUT)
            {
                continue;
            }
            break;
        }
        DWORD status = DBG_CONTINUE;
        switch (event.dwDebugEventCode)
        {
            case CREATE_PROCESS_DEBUG_EVENT:
                if (event.u.CreateProcessInfo.hFile)
                {
                    CloseHandle(event.u.CreateProcessInfo.hFile);
                }
                break;
            case LOAD_DLL_DEBUG_EVENT:
                if (event.u.LoadDll.hFile)
                {
                    CloseHandle(event.u.LoadDll.hFile);
                }
                break;
            case EXCEPTION_DEBUG_EVENT:
                if (!initialBreakpoint &&
                    event.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT)
                {
                    initialBreakpoint = true;
                }
                else if (!wowBreakpoint &&
                         event.u.Exception.ExceptionRecord.ExceptionCode == 0x4000001f)
                {
                    wowBreakpoint = true;
                }
                else
                {
                    status = DBG_EXCEPTION_NOT_HANDLED;
                }
                break;
            case EXIT_PROCESS_DEBUG_EVENT:
                exited = true;
                exitCode = event.u.ExitProcess.dwExitCode;
                break;
        }
        if (!ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status))
        {
            break;
        }
    }
    if (!exited)
    {
        TerminateProcess(process.hProcess, 1);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    bool ok = exited && exitCode == 0 && initialBreakpoint;
    std::cout << "NATIVE DEBUG LAUNCH " << (ok ? "PASS" : "FAIL")
              << ": entry_breakpoint=" << initialBreakpoint << " exit=" << exitCode << '\n';
    return ok ? 0 : 1;
}
