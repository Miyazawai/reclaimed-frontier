@echo off
setlocal
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0." >nul
)
set EXE=D:\ReclaimedFrontier\Saved\StagedBuilds\Windows\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe
if not exist "%EXE%" (
    set EXE=D:\ReclaimedFrontier\Saved\StagedBuilds\Windows\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe
)
if not exist "%EXE%" (
    echo [ERROR] Staged executable not found at %EXE%
    echo Run scripts\stage_ue5_demo.cmd Shipping first.
    pause
    exit /b 1
)
if "%~1"=="" (
    start "" "%EXE%" -ResX=2560 -ResY=1440 -Windowed
) else (
    start "" "%EXE%" %*
)
