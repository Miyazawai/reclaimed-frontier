@echo off
setlocal enabledelayedexpansion
set CFG=%~1
if "%CFG%"=="" set CFG=Development
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "%~dp0.."
)
set ROOT=D:\ReclaimedFrontier
set STUB=%ROOT%\.scratch\CookStage
if not exist "%STUB%\Config" mkdir "%STUB%\Config"
if exist "%STUB%\Content" rmdir /S /Q "%STUB%\Content"
mklink /J "%STUB%\Content" "%ROOT%\Content" >nul
copy /Y "%ROOT%\Config\DefaultEngine.ini" "%STUB%\Config\DefaultEngine.ini" >nul
copy /Y "%ROOT%\Config\DefaultGame.ini" "%STUB%\Config\DefaultGame.ini" >nul
copy /Y "%ROOT%\Config\DefaultInput.ini" "%STUB%\Config\DefaultInput.ini" >nul

> "%STUB%\ReclaimedFrontier.uproject" echo {
>> "%STUB%\ReclaimedFrontier.uproject" echo   "FileVersion": 3,
>> "%STUB%\ReclaimedFrontier.uproject" echo   "EngineAssociation": "5.8",
>> "%STUB%\ReclaimedFrontier.uproject" echo   "Category": "",
>> "%STUB%\ReclaimedFrontier.uproject" echo   "Description": "Cook/Stage stub",
>> "%STUB%\ReclaimedFrontier.uproject" echo   "Plugins": [
>> "%STUB%\ReclaimedFrontier.uproject" echo     { "Name": "ProceduralMeshComponent", "Enabled": true },
>> "%STUB%\ReclaimedFrontier.uproject" echo     { "Name": "Landmass", "Enabled": false }
>> "%STUB%\ReclaimedFrontier.uproject" echo   ]
>> "%STUB%\ReclaimedFrontier.uproject" echo }

call "D:\UE_5\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%STUB%\ReclaimedFrontier.uproject" -noP4 -platform=Win64 -clientconfig=%CFG% -cook -stage -pak -iostore -skipbuild -nocompile -nocompileeditor -map=/Engine/Maps/Entry -AdditionalCookerOptions="-CookDir=/Game/Assets -CookDir=/Engine/BasicShapes -CookDir=/Engine/EngineFonts -CookDir=/Engine/EngineSky" -stagingdirectory="%ROOT%\Saved\StagedBuilds" -unattended -utf8output
if errorlevel 1 exit /b %errorlevel%

set STAGE=%ROOT%\Saved\StagedBuilds\Windows
if not exist "%STAGE%\ReclaimedFrontier\Binaries\Win64" mkdir "%STAGE%\ReclaimedFrontier\Binaries\Win64"
if not exist "%STAGE%\ReclaimedFrontier\Content\Data" mkdir "%STAGE%\ReclaimedFrontier\Content\Data"
if /I "%CFG%"=="Shipping" (
    if exist "%ROOT%\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe" (
        copy /Y "%ROOT%\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe" "%STAGE%\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe" >nul
    )
    > "%STAGE%\Play_ReclaimedFrontier.cmd" echo @echo off
    >> "%STAGE%\Play_ReclaimedFrontier.cmd" echo start "" "%%~dp0ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier-Win64-Shipping.exe" -ResX=2560 -ResY=1440 -Windowed %%*
) else (
    copy /Y "%ROOT%\Binaries\Win64\ReclaimedFrontier.exe" "%STAGE%\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe" >nul
    > "%STAGE%\Play_ReclaimedFrontier.cmd" echo @echo off
    >> "%STAGE%\Play_ReclaimedFrontier.cmd" echo start "" "%%~dp0ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe" -ResX=2560 -ResY=1440 -Windowed %%*
)
if exist "%STAGE%\ReclaimedFrontier.exe" del /F /Q "%STAGE%\ReclaimedFrontier.exe" >nul
if exist "%ROOT%\Binaries\Win64\*.dll" copy /Y "%ROOT%\Binaries\Win64\*.dll" "%STAGE%\ReclaimedFrontier\Binaries\Win64\" >nul
if exist "%ROOT%\Binaries\Win64\D3D12" xcopy /E /I /Y "%ROOT%\Binaries\Win64\D3D12" "%STAGE%\ReclaimedFrontier\Binaries\Win64\D3D12" >nul
if exist "%ROOT%\Binaries\Win64\DML" xcopy /E /I /Y "%ROOT%\Binaries\Win64\DML" "%STAGE%\ReclaimedFrontier\Binaries\Win64\DML" >nul
copy /Y "%ROOT%\ReclaimedFrontier.uproject" "%STAGE%\ReclaimedFrontier\ReclaimedFrontier.uproject" >nul
xcopy /E /I /Y "%ROOT%\Config" "%STAGE%\ReclaimedFrontier\Config" >nul
xcopy /E /I /Y "%ROOT%\Content\Data" "%STAGE%\ReclaimedFrontier\Content\Data" >nul
echo Standalone build [%CFG%] staged cleanly at %STAGE%
exit /b 0