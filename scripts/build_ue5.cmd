@echo off
setlocal
set CFG=%~1
if "%CFG%"=="" set CFG=Development
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0.."
)
call "D:\UE_5\UE_5.8\Engine\Build\BatchFiles\Build.bat" ReclaimedFrontier Win64 %CFG% "D:\ReclaimedFrontier\ReclaimedFrontier.uproject" -WaitMutex -NoHotReloadFromIDE -DisableUba -MaxParallelActions=4
exit /b %errorlevel%
