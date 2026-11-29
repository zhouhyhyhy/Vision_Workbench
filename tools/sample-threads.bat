@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0sample-threads.ps1" %*
echo.
pause
