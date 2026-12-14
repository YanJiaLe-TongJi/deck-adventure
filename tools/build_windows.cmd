@echo off
setlocal EnableExtensions
set "VSLANG=1033"
for %%P in ("%~dp0..") do set "PROJECT=%%~fP"
set "SDK=%~1"
if not defined SDK set "SDK=%PROJECT%\third_party\cocos2d-x"
set "BUILD=%~2"
if not defined BUILD set "BUILD=%PROJECT%\build\windows"
if not exist "%SDK%\cocos\CMakeLists.txt" (
  echo Run python tools\prepare_sdk.py first, or supply the SDK directory.
  exit /b 1
)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
if not defined VSROOT exit /b 2
call "%VSROOT%\VC\Auxiliary\Build\vcvarsamd64_x86.bat" >nul
if errorlevel 1 exit /b 2
set "CMAKE=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
"%CMAKE%" -S "%PROJECT%" -B "%BUILD%" -G Ninja "-DCMAKE_MAKE_PROGRAM=%NINJA%" -DCMAKE_BUILD_TYPE=Release -DDECK_BUILD_GAME=ON -DBUILD_TESTING=ON "-DCOCOS2DX_ROOT_PATH=%SDK%"
if errorlevel 1 exit /b 3
"%CMAKE%" --build "%BUILD%" --parallel 10
if errorlevel 1 exit /b 4
"%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe" --test-dir "%BUILD%" --output-on-failure
exit /b %errorlevel%
