@echo off
setlocal
set "REPLAY=%TEMP%\deck-win-%RANDOM%-%RANDOM%.deckreplay"
"%~dp0deck_solver.exe" solve --seed 42 --out "%REPLAY%"
if errorlevel 1 goto failed
"%~dp0deck_solver.exe" replay "%REPLAY%" --trace
if errorlevel 1 goto failed
echo.
echo PASS - the winning line was found and independently replayed.
echo Replay file: "%REPLAY%"
if /i not "%~1"=="--no-pause" pause
exit /b 0
:failed
echo FAIL - check the first error above.
if /i not "%~1"=="--no-pause" pause
exit /b 1
