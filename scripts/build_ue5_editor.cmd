@echo off
setlocal
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "D:\program\??"
)
call "D:\UE_5\UE_5.8\Engine\Build\BatchFiles\Build.bat" ReclaimedFrontierEditor Win64 Development "D:\ReclaimedFrontier\ReclaimedFrontier.uproject" -WaitMutex -NoHotReloadFromIDE
exit /b %errorlevel%
