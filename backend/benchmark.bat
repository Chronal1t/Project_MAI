@echo off
setlocal
cd /d "%~dp0"
if not exist build\benchmarks mkdir build\benchmarks
 g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc ^
 src/tasks.cpp src/algorithms_search.cpp src/algorithms_sort.cpp benchmarks/integrated.cpp ^
 -o build/benchmarks/integrated.exe
if errorlevel 1 exit /b 1
build\benchmarks\integrated.exe %*
exit /b %errorlevel%
