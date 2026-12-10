@echo off
setlocal EnableExtensions
set "OUTPUT=%TEMP%\deck-campaign-%RANDOM%-%RANDOM%"
mkdir "%OUTPUT%" || exit /b 1
for %%S in (42 1 2) do (
  call :verify grove %%S
  if errorlevel 1 goto :failed
)
for %%S in (42 1 6) do (
  call :verify docks %%S
  if errorlevel 1 goto :failed
)
echo PASS - six three-act runs verified on floor 48. Recordings: "%OUTPUT%"
if /i not "%~1"=="--no-pause" pause
exit /b 0

:verify
"%~dp0deck_act1.exe" solve %2 %1 "%OUTPUT%\%1-%2.campaign"
if errorlevel 1 exit /b 1
"%~dp0deck_act1.exe" replay "%OUTPUT%\%1-%2.campaign"
exit /b %errorlevel%

:failed
echo FAIL - see the last command above.
if /i not "%~1"=="--no-pause" pause
exit /b 1
