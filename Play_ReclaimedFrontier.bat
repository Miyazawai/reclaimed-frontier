@echo off
setlocal
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0."
)
set STAGE_EXE=D:\ReclaimedFrontier\Saved\StagedBuilds\Windows\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe
if not exist "%STAGE_EXE%" (
    echo [Reclaimed Frontier] Staged demo not found, building and staging now...
    call "D:\ReclaimedFrontier\scripts\build_ue5.cmd"
    if errorlevel 1 exit /b %errorlevel%
    call "D:\ReclaimedFrontier\scripts\stage_ue5_demo.cmd"
    if errorlevel 1 exit /b %errorlevel%
)
start "" "%STAGE_EXE%" /Engine/Maps/Entry?Game=/Script/ReclaimedFrontier.ReclaimedFrontierGameMode -ResX=1600 -ResY=900 -Windowed
exit /b 0