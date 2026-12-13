# Настройка и запуск

## Windows (основная сборка)

1. Установить Docker Desktop с Docker Compose, запустить Docker.
2. Установить libpq для используемого MinGW-w64 (например, пакет PostgreSQL в той же среде MSYS2, где установлен g++). Нужны заголовки `libpq-fe.h`, импортная библиотека и DLL. Если библиотека находится отдельно от g++, задать в PowerShell `$env:PGROOT = 'C:\path\to\postgresql-client'`. Каталог должен содержать `include`, `lib`, `bin`. Не смешивать 32- и 64-битные библиотеки. Если сторонняя MSVC-библиотека не линкуется GCC, использовать libpq из той же MinGW-среды.
3. Из корня проекта выполнить `powershell -NoProfile -ExecutionPolicy Bypass -File .\backend\db-setup.ps1`. Скрипт создаёт локальный файл `.env` при отсутствии, генерирует пароль при первичной настройке, запускает контейнер PostgreSQL 18 и применяет миграции 001–005. Повторный запуск пропускает уже применённые версии. Существующую базу не удаляет. При ошибке миграции необходимо исправить причину, а не сбрасывать volume.
4. Выполнить `.\backend\dev.bat` и открыть http://localhost:8080. Остановка сервера: Ctrl+C. Повторный запуск: `.\backend\run.bat` или `dev.bat` после изменений исходников.

Файлы `.env`, `.secrets/postgres_password.txt` и результаты сборки исключены из Git. Не удалять файл пароля и том `postgres_data` при обновлении проекта. `docker compose stop` сохраняет данные; `docker compose down -v` удаляет том — для обычной работы не использовать.

Если порт 5432 занят, изменить `POSTGRES_PORT` в `.env` до запуска контейнера. `db-env.ps1` передаёт серверу те же `PGHOST`, `PGPORT`, `PGDATABASE`, `PGUSER` и путь к файлу пароля. Пароль не передаётся в аргументах процесса.

## Тестирование

- `backend\test.bat` — модульные тесты на изолированном хранилище и сетевой тест двух одновременных соединений.
- `backend\test-db.bat` — реальная БД: отдельная временная база с миграциями, проверка HTTP-обработчиков, параллельные изменения и повторный вход в новом процессе. База удаляется после завершения; рабочая БД не изменяется.
- `backend\benchmark.bat` — замеры алгоритмов на массивах до 50000 задач.
- `backend\tests\http_smoke.ps1` — проверка запущенного HTTP-сервера в отдельной тестовой учётной записи.

## Альтернативная сборка CMake

Windows MSVC: Developer PowerShell, установленный vcpkg, заданный `VCPKG_ROOT`, затем `cmake --preset windows` и `cmake --build --preset windows-release`. Перед запуском из backend загрузить настройки `. .\db-env.ps1`, добавить каталог DLL libpq в PATH и запустить `build\Release\taskmanager.exe`. Основной способ запуска — MinGW через BAT.

Linux: установить CMake, GCC, libpq-dev и OpenSSL development headers. `cmake -S . -B /tmp/taskmanager-build && cmake --build /tmp/taskmanager-build -j` и `ctest --test-dir /tmp/taskmanager-build --output-on-failure`. Для реального запуска настроить PostgreSQL, применить миграции и передать переменные PGHOST, PGPORT, PGDATABASE, PGUSER, TASKMANAGER_PASSWORD_FILE. Запускать из каталога backend. На Windows используется WinSock2/BCrypt, на Linux — POSIX/OpenSSL.
