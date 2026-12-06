@echo off
setlocal
set "EXE_DEV=D:\ReclaimedFrontier\Saved\StagedBuilds\Windows\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe"
set "EXE_SHIP=D:\ReclaimedFrontier\Saved\StagedBuilds\Windows\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe"
if exist "%EXE_DEV%" (
    start "" "%EXE_DEV%" -ResX=2560 -ResY=1440 -Windowed %*
    exit /b 0
)
if exist "%EXE_SHIP%" (
    start "" "%EXE_SHIP%" -ResX=2560 -ResY=1440 -Windowed %*
    exit /b 0
)
echo [Reclaimed Frontier] Staged executable not found. Run scripts\stage_ue5_demo.cmd first.
pause
exit /b 1
