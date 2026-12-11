@echo off
setlocal
cd /d "%~dp0"

set OUT=taskmanager.exe

g++ -std=c++17 -g -Wall -Wextra -Wpedantic ^
    src/http.cpp src/main.cpp src/router.cpp src/server.cpp ^
    src/tasks.cpp src/validation.cpp src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp ^
    -o "%OUT%" -lws2_32

if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)

echo BUILD OK: %OUT%
endlocal
exit /b 0
