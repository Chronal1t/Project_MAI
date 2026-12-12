cmake_minimum_required(VERSION 3.21) # Минимальная рабочая версия CMake

project(taskmanager LANGUAGES CXX) # Имя проекта и язык (CXX - это C++), на этом этапе CMake определяет и проверяет компилятор C++, используется MSVC

set(CMAKE_CXX_STANDARD 17) # Выбирает C++17 для создаваемых далее целей сборки
set(CMAKE_CXX_STANDARD_REQUIRED ON) # Требует поддержку выбранного стандарта
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PostgreSQL REQUIRED) # Поиск библиотек и заголовочных файлов для PostgreSQL (libpq), REQUIRED - обязательная зависимость

add_library(task_storage STATIC
    backend/src/validation.cpp
    backend/src/algorithms/sort/Addition.cpp
    backend/src/storage/postgres_connection.cpp
    backend/src/storage/task_repository.cpp
    backend/src/storage/user_repository.cpp
    backend/src/storage/team_repository.cpp
    backend/src/storage/tag_repository.cpp
    backend/src/storage/dependency_repository.cpp
    backend/src/storage/import_repository.cpp
)
target_include_directories(task_storage PUBLIC backend/src/storage)
target_link_libraries(task_storage PUBLIC PostgreSQL::PostgreSQL)

if(MSVC)
    target_compile_options(task_storage PRIVATE /utf-8 /W4)
    target_compile_definitions(task_storage PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(WIN32)
    add_executable(taskmanager
        backend/src/main.cpp
        backend/src/tasks.cpp
        backend/src/http.cpp
        backend/src/server.cpp
        backend/src/router.cpp
        backend/src/validation.cpp
        backend/src/controllers.cpp
        backend/src/importer.cpp
        backend/src/algorithms_search.cpp
        backend/src/algorithms_sort.cpp
        backend/src/graph.cpp
        backend/src/tags.cpp
        backend/src/algorithms/sort/Addition.cpp
        backend/src/auth.cpp
        backend/src/auth_crypto.cpp
        backend/src/auth_sessions.cpp
        backend/src/teams.cpp
        backend/src/exporter.cpp
    )
    target_link_libraries(taskmanager PRIVATE ws2_32 bcrypt) # Подключение WinSock к серверу

    if(MSVC)
        target_compile_options(taskmanager PRIVATE /utf-8 /W3 /wd4996 /wd4267)
    endif()
endif()
