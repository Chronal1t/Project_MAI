@echo off
setlocal
cd /d "%~dp0"
if not exist build\tests (
    mkdir build\tests || exit /b 1
)

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/validation.cpp tests/validation_test.cpp ^
    -o build/tests/validation_test.exe
if errorlevel 1 exit /b 1
build\tests\validation_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp tests/api_test.cpp -o build/tests/api_test.exe
if errorlevel 1 exit /b 1
build\tests\api_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp ^
    src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp tests/integration_test.cpp -o build/tests/integration_test.exe
if errorlevel 1 exit /b 1
build\tests\integration_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp ^
    src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp tests/tags_graph_test.cpp -o build/tests/tags_graph_test.exe
if errorlevel 1 exit /b 1
build\tests\tags_graph_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp ^
    src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp src/auth.cpp src/auth_crypto.cpp src/auth_sessions.cpp src/teams.cpp src/exporter.cpp ^
    tests/auth_export_test.cpp -o build/tests/auth_export_test.exe -lbcrypt
if errorlevel 1 exit /b 1
build\tests\auth_export_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/http.cpp src/validation.cpp src/tasks.cpp src/router.cpp ^
    src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp ^
    src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp src/auth.cpp src/auth_crypto.cpp src/auth_sessions.cpp src/teams.cpp src/exporter.cpp ^
    tests/team_test.cpp -o build/tests/team_test.exe -lbcrypt
if errorlevel 1 exit /b 1
build\tests\team_test.exe
if errorlevel 1 exit /b 1

g++ -std=c++17 -pthread -Wall -Wextra -Wpedantic -Isrc ^
    src/tasks.cpp src/http.cpp src/validation.cpp src/server.cpp src/thread_pool.cpp tests/concurrency_test.cpp ^
    -o build/tests/concurrency_test.exe -lws2_32
if errorlevel 1 exit /b 1
build\tests\concurrency_test.exe
if errorlevel 1 exit /b 1

echo ALL TESTS PASSED
endlocal
exit /b 0
