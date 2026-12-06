@echo off
setlocal
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0.."
)
call "D:\UE_5\UE_5.8\Engine\Build\BatchFiles\Build.bat" ReclaimedFrontierEditor Win64 Development "D:\ReclaimedFrontier\ReclaimedFrontier.uproject" -WaitMutex -NoHotReloadFromIDE -DisableUba -MaxParallelActions=4
exit /b %errorlevel%
