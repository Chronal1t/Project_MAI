@echo off
setlocal
cd /d "%~dp0"

set SRC=src
set OUT=taskmanager.exe

g++ -std=c++17 -g -Wall -Wextra ^
    %SRC%\main.cpp ^
    %SRC%\tasks.cpp ^
    %SRC%\http.cpp ^
    %SRC%\server.cpp ^
    %SRC%\router.cpp ^
    -o %OUT% -lws2_32

if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)

echo BUILD OK: %OUT%
endlocal