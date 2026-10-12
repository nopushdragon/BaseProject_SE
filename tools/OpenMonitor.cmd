@echo off
setlocal
rem This only checks and opens the monitor; it never starts or replaces a game process.
powershell -NoProfile -Command "try { $s=Invoke-RestMethod 'http://127.0.0.1:8765/api/health' -TimeoutSec 2; if (-not $s.running) { exit 1 }; exit 0 } catch { exit 1 }"
if errorlevel 1 (
    echo Monitor is not running on port 8765.
    echo Run x64\Release\SimpleGame.exe first. Rebuild if the monitor assets are missing.
    echo If you changed --monitor-port, open that port in your browser.
    pause
    exit /b 1
)
start "" "http://127.0.0.1:8765/"
