@echo off
setlocal
cd /d "%~dp0"
if not exist build\tests (
    mkdir build\tests || exit /b 1
)

g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc ^
    src/validation.cpp tests/validation_test.cpp ^
    -o build/tests/validation_test.exe
if errorlevel 1 exit /b 1
build\tests\validation_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp tests/api_test.cpp -o build/tests/api_test.exe
if errorlevel 1 exit /b 1
build\tests\api_test.exe
if errorlevel 1 exit /b 1

echo ALL TESTS PASSED
endlocal
exit /b 0
