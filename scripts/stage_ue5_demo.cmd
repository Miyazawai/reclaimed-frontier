@echo off
setlocal enabledelayedexpansion
if not exist "D:\ReclaimedFrontier" (
    mklink /J "D:\ReclaimedFrontier" "D:\program\??"
)
set ROOT=D:\ReclaimedFrontier
set STUB=%ROOT%\.scratch\CookStage
if not exist "%STUB%\Config" mkdir "%STUB%\Config"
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

call "D:\UE_5\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%STUB%\ReclaimedFrontier.uproject" -noP4 -platform=Win64 -clientconfig=Development -cook -stage -pak -skipiostore -skipbuild -nocompile -nocompileeditor -map=/Engine/Maps/Entry -AdditionalCookerOptions="-CookDir=/Engine/BasicShapes -CookDir=/Engine/EngineFonts" -stagingdirectory="%ROOT%\Saved\StagedBuilds" -unattended -utf8output
if errorlevel 1 exit /b %errorlevel%

set STAGE=%ROOT%\Saved\StagedBuilds\Windows
if not exist "%STAGE%\ReclaimedFrontier\Binaries\Win64" mkdir "%STAGE%\ReclaimedFrontier\Binaries\Win64"
if not exist "%STAGE%\ReclaimedFrontier\Content\Data" mkdir "%STAGE%\ReclaimedFrontier\Content\Data"
copy /Y "%ROOT%\Binaries\Win64\ReclaimedFrontier.exe" "%STAGE%\ReclaimedFrontier\Binaries\Win64\ReclaimedFrontier.exe" >nul
if exist "%ROOT%\Binaries\Win64\*.dll" copy /Y "%ROOT%\Binaries\Win64\*.dll" "%STAGE%\ReclaimedFrontier\Binaries\Win64\" >nul
copy /Y "%ROOT%\ReclaimedFrontier.uproject" "%STAGE%\ReclaimedFrontier\ReclaimedFrontier.uproject" >nul
xcopy /E /I /Y "%ROOT%\Config" "%STAGE%\ReclaimedFrontier\Config" >nul
xcopy /E /I /Y "%ROOT%\Content\Data" "%STAGE%\ReclaimedFrontier\Content\Data" >nul
echo Standalone build staged cleanly at %STAGE%
exit /b 0