@echo off
setlocal
cd /d "%~dp0"
call pg-client.bat || exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run-server.ps1"
exit /b %errorlevel%
