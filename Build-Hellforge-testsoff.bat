@echo off
setlocal
title DOOM HELLFORGE - Release build without tests
echo HELLFORGE release build: tests off, build only the game engine, two parallel jobs.
echo.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Build-Hellforge.ps1" -TestsOff -ParallelJobs 2 %*
set "build_result=%ERRORLEVEL%"
echo.
if not "%build_result%"=="0" echo Build failed. See the message and log above.
pause
exit /b %build_result%
