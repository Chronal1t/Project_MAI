@echo off
setlocal
cd /d "%~dp0"
call pg-client.bat || exit /b 1
set "PGLINK=-lpq"
if exist "%PGROOT%\lib\libpq.lib" set "PGLINK="%PGROOT%\lib\libpq.lib""
g++ -std=c++17 -g -Wall -Wextra -Wpedantic -pthread -DTASKMANAGER_POSTGRES -DWIN32_LEAN_AND_MEAN -DNOMINMAX ^
    -I"%PGINCLUDE%" -L"%PGROOT%\lib" ^
    src/http.cpp src/main.cpp src/router.cpp src/routes.cpp src/server.cpp src/thread_pool.cpp ^
    src/tasks.cpp src/validation.cpp src/controllers.cpp src/importer.cpp src/algorithms_search.cpp src/algorithms_sort.cpp src/graph.cpp src/tags.cpp src/algorithms/sort/Addition.cpp src/auth.cpp src/auth_crypto.cpp src/auth_sessions.cpp src/teams.cpp src/exporter.cpp src/database.cpp ^
    src/storage/postgres_connection.cpp src/storage/task_repository.cpp src/storage/user_repository.cpp src/storage/team_repository.cpp src/storage/tag_repository.cpp src/storage/dependency_repository.cpp src/storage/import_repository.cpp ^
    -o taskmanager.exe %PGLINK% -lws2_32 -lbcrypt
if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)
echo BUILD OK: taskmanager.exe
exit /b 0
