@echo off
setlocal
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0."
)
if not exist "D:\ReclaimedFrontier\Binaries\Win64\UnrealEditor-ReclaimedFrontier.dll" (
    echo [Reclaimed Frontier] Building UE5 Editor module (requires .NET Framework 4.8 Targeting Pack)...
    call "D:\ReclaimedFrontier\scripts\build_ue5_editor.cmd"
    if errorlevel 1 (
        echo Please check ".NET Framework 4.8 Targeting Pack" in Visual Studio Installer, or run Play_ReclaimedFrontier.bat directly!
        pause
        exit /b 1
    )
)
start "" "D:\UE_5\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "D:\ReclaimedFrontier\ReclaimedFrontier.uproject"
exit /b 0