cmake_minimum_required(VERSION 3.21) # Минимальная рабочая версия CMake

project(taskmanager LANGUAGES CXX) # Имя проекта и язык (CXX - это C++), на этом этапе CMake определяет и проверяет компилятор C++, используется MSVC

set(CMAKE_CXX_STANDARD 17) # Выбирает C++17 для создаваемых далее целей сборки
set(CMAKE_CXX_STANDARD_REQUIRED ON) # Требует поддержку выбранного стандарта
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PostgreSQL REQUIRED) # Поиск библиотек и заголовочных файлов для PostgreSQL (libpq), REQUIRED - обязательная зависимость

add_executable(db_check backend/tools/db_check.cpp)
target_link_libraries(db_check PRIVATE PostgreSQL::PostgreSQL) # PRIVATE - зависимость нужна самой цели, а не ее потребителям, PostgreSQL::PostgreSQL - найденная библиотека

if(MSVC)
    target_compile_options(db_check PRIVATE /utf-8 /W4)
    target_compile_definitions(db_check PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(WIN32)
    add_executable(taskmanager
        backend/src/main.cpp
        backend/src/tasks.cpp
        backend/src/http.cpp
    )
    target_link_libraries(taskmanager PRIVATE ws2_32) # Подключение WinSock к серверу

    if(MSVC)
        target_compile_options(taskmanager PRIVATE /utf-8 /W3 /wd4996 /wd4267)
    endif()
endif()
