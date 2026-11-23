# Запуск проекта

Учебный проект по управлению задачами и командной работе. Сервер пишем на C++17. PostgreSQL запускается в Docker.

Подключение к PostgreSQL проверяется отдельной программой `db_check`.

Основные команды выполняются в PowerShell из корня репозитория `Project_MAI`.
Для базы нужен Docker Desktop с Linux-контейнерами. Для сборки C++ нужны
Visual Studio 2022 с компонентами C++, CMake 3.21 или новее и vcpkg.

## PostgreSQL

Открываем Docker Desktop. При первой настройке создаём `.env` и файл пароля.

```powershell
if (-not (Test-Path -LiteralPath .env)) {
    Copy-Item .env.example .env
}
New-Item -ItemType Directory -Path .secrets -Force | Out-Null
if (-not (Test-Path -LiteralPath .secrets/postgres_password.txt)) {
    $databasePasswordBytes = New-Object byte[] 32
    $databasePasswordGenerator = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    $databasePasswordGenerator.GetBytes($databasePasswordBytes)
    $databasePasswordGenerator.Dispose()
    $databasePassword = [BitConverter]::ToString($databasePasswordBytes).Replace('-', '')
    Set-Content -LiteralPath .secrets/postgres_password.txt -Value $databasePassword -Encoding ascii -NoNewline
}
```

В `.env` записаны имя базы, пользователь и порт. Пароль находится в
`.secrets/postgres_password.txt` и передаётся контейнеру через Compose secret.
Эти локальные файлы добавлены в `.gitignore`.

Запускаем базу и проверяем, что она отвечает.

```powershell
docker compose config --quiet
docker compose up -d --wait postgres
docker compose ps
docker compose exec postgres psql -U taskmanager_admin -d taskmanager -c "SELECT 1;"
```

При настройках по умолчанию база называется `taskmanager`, адрес `127.0.0.1:5432`,
пользователь `taskmanager_admin`. Это административная учётная запись базы.

Если менять имя базы или пользователя в `.env`, их нужно поменять и в команде `psql`.
Настройки пользователя, базы и пароля применяются при первом создании тома.
Для смены пароля в уже созданной базе нужна команда PostgreSQL `ALTER ROLE`.

Данные хранятся в томе `postgres_data`. После `docker compose down` они сохраняются.
Команда `docker compose down -v` удаляет том вместе с данными.

## Сборка C++

Открываем Developer PowerShell for VS 2022 и переходим в корень репозитория.
В `VCPKG_ROOT` указываем путь к vcpkg. Для встроенного vcpkg в Community Edition
подходят следующие команды.

```powershell
$env:VCPKG_ROOT = "$env:ProgramFiles\Microsoft Visual Studio\2022\Community\VC\vcpkg"
cmake --preset windows
cmake --build --preset windows-release
```

В `vcpkg.json` записаны библиотеки и версия каталога пакетов. При первой сборке
vcpkg скачивает и собирает зависимости. При повторной сборке используются готовые пакеты.

В `CMakePresets.json` выбраны MSVC и x64. Результат сборки находится в
`backend/build/Release`. Там будут `taskmanager.exe`, `db_check.exe` и нужные DLL.

Служебные файлы сборки vcpkg находятся в `%TEMP%/taskmanager-vcpkg`.
Так удалось собрать OpenSSL при расположении проекта в папке с кириллицей.
Установленные для проекта пакеты находятся в `backend/build/vcpkg_installed`.

## Проверка базы из C++

После запуска PostgreSQL задаём параметры подключения и запускаем `db_check`.

```powershell
$env:PGHOST = '127.0.0.1'
$env:PGPORT = '5432'
$env:PGDATABASE = 'taskmanager'
$env:PGUSER = 'taskmanager_admin'
.\backend\build\Release\db_check.exe
```

`PGHOST`, `PGPORT`, `PGDATABASE` и `PGUSER` читает C++-программа.
При изменении настроек базы нужно задать соответствующие значения этих переменных.
Файл `.env` используется Docker Compose.

Пароль `db_check` читает из `.secrets/postgres_password.txt`. Путь к другому файлу
можно передать первым аргументом. Затем программа открывает соединение через
`libpq` и выполняет `SELECT 1`. Параметр `connect_timeout` равен 5 секундам.

При успешном подключении вывод будет таким.

```text
Connected to taskmanager at 127.0.0.1:5432 as taskmanager_admin
SELECT 1 -> 1
```

Код завершения 0 означает успех, 1 означает ошибку подключения или проверки.
При лишних аргументах программа выводит подсказку и возвращает 2.

## Запуск HTTP-сервера

Из корня репозитория переходим в `backend` и запускаем собранный сервер.
Из этого каталога сервер сможет найти файлы в `frontend`.

```powershell
Set-Location backend
.\build\Release\taskmanager.exe
```

После запуска страница доступна по адресу [http://localhost:8080](http://localhost:8080).

## Сборка через build.bat

В проекте также есть первый вариант сборки через `build.bat`.
Команды выполняются в Developer Command Prompt for VS 2022 из корня репозитория.
Скрипт использует MSVC, C++17 и исходники SQLite из `backend/third_party`.

```cmd
cd backend
build.bat
```

После сборки, находясь в `backend`, запускаем сервер.

```cmd
run.bat
```

## Папки проекта

```text
Project_MAI/
├── backend/
│   ├── src/                # Код HTTP-сервера и текущие модели
│   ├── tools/
│   │   └── db_check.cpp    # Проверка подключения к PostgreSQL
│   ├── third_party/        # SQLite из первоначального прототипа
│   ├── build/              # Сгенерированные файлы сборки и зависимости
│   ├── build.bat           # Первоначальный способ сборки сервера
│   └── run.bat
├── frontend/               # HTML, CSS и JavaScript
├── docs/
│   ├── api.md              # Проект контракта API
│   ├── architecture.md     # Проект архитектуры
│   └── development.md      # Настройка, сборка и запуск
├── CMakeLists.txt          # Состав C++-программ и подключаемые библиотеки
├── CMakePresets.json       # Общие параметры сборки MSVC x64
├── vcpkg.json              # Зависимости и версия каталога пакетов
├── compose.yaml            # Запуск PostgreSQL
├── .env.example            # Образец локальных параметров Compose
├── .env                    # Локальные параметры Compose
├── .secrets/               # Локальный файл пароля
├── .gitignore
└── README.md
```

Каталог `backend/build/` создаётся при сборке и добавлен в `.gitignore`.
