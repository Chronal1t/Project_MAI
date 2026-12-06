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

## Миграции PostgreSQL

Для пустой базы есть `backend/migrations/001_initial_schema.sql`. Он создаёт
таблицы и записывает версию `1` в `schema_migrations`.

На одной базе `001` запускаем один раз. Если потом нужно поменять таблицы,
добавляем новый файл. По журналу видно, что уже запускали.

Поднимаем `postgres` и выполняем команды из корня проекта. Если поменяли
имя базы или логин в `.env`, подставляем их после `-d` и `-U`.

```powershell
$postgresContainerId = docker compose ps -q postgres
if ($LASTEXITCODE -ne 0 -or -not $postgresContainerId) {
    throw 'Сервис postgres не запущен.'
}
docker cp .\backend\migrations\001_initial_schema.sql "${postgresContainerId}:/tmp/001_initial_schema.sql"
if ($LASTEXITCODE -ne 0) { throw 'Не удалось скопировать миграцию 001.' }

docker compose exec -T postgres psql -X --set=ON_ERROR_STOP=1 -U taskmanager_admin -d taskmanager --file=/tmp/001_initial_schema.sql
if ($LASTEXITCODE -ne 0) { throw 'Миграция 001 не применена.' }

docker compose exec -T postgres psql -X --set=ON_ERROR_STOP=1 -U taskmanager_admin -d taskmanager --command='TABLE public.schema_migrations;'
if ($LASTEXITCODE -ne 0) { throw 'Не удалось прочитать журнал миграций.' }
```

Если всё прошло, последняя команда покажет версию `1` в журнале.
При ошибке до `COMMIT` база откатит и таблицы, и запись о миграции.

### Проверка в отдельной базе

Если хотим сначала попробовать миграцию отдельно, запускаем временный
контейнер без сети. После проверки он удалится вместе с данными.

```powershell
$migrationTestContainer = 'project-mai-migration-test-' + [guid]::NewGuid().ToString('N').Substring(0, 8)
docker run --detach --rm --name $migrationTestContainer --network none --tmpfs /var/lib/postgresql:rw --env POSTGRES_HOST_AUTH_METHOD=trust --env POSTGRES_DB=taskmanager_migration_test --env POSTGRES_USER=migration_test postgres:18.7-bookworm
if ($LASTEXITCODE -ne 0) { throw 'Не удалось создать тестовый контейнер.' }

try {
    $migrationTestReady = $false
    for ($migrationTestAttempt = 0; $migrationTestAttempt -lt 30; $migrationTestAttempt++) {
        docker exec $migrationTestContainer pg_isready -q -h 127.0.0.1 -U migration_test -d taskmanager_migration_test
        if ($LASTEXITCODE -eq 0) {
            $migrationTestReady = $true
            break
        }
        Start-Sleep -Milliseconds 500
    }
    if (-not $migrationTestReady) { throw 'Тестовая база не запустилась.' }

    docker cp .\backend\migrations "${migrationTestContainer}:/tmp/migrations"
    if ($LASTEXITCODE -ne 0) { throw 'Не удалось скопировать SQL-файлы.' }

    docker exec $migrationTestContainer psql -X --set=ON_ERROR_STOP=1 -U migration_test -d taskmanager_migration_test --file=/tmp/migrations/001_initial_schema.sql
    if ($LASTEXITCODE -ne 0) { throw 'Ошибка тестового применения 001.' }
}
finally {
    docker stop $migrationTestContainer
    if ($LASTEXITCODE -ne 0) { Write-Warning 'Не удалось остановить тестовый контейнер.' }
}
```

### Правила текущей схемы

Когда участник берёт командную задачу, пишем его ID в `owner_id`.
`team_id` остаётся прежним.

| `owner_id` | `team_id` | Что это за задача |
|---|---|---|
| `NULL` | ID команды | Командную задачу ещё никто не взял |
| ID пользователя | ID команды | Участник взял командную задачу |
| ID пользователя | `NULL` | Личная задача |
| `NULL` | `NULL` | Нельзя, нужна команда или владелец |

База проверяет, что пользователь и команда существуют. Доступ к задачам
и членство в команде будем проверять в приложении.

- `name` и `deadline` храним как `TEXT`. Когда срока нет, ставим `NULL`.
  Пустую строку или одни пробелы база не примет. Формат срока пока любой.
- Приоритет указываем сами, целое число от `0` до `5`. Статус новой задачи
  по умолчанию `false`, у выполненной он `true`.
- Названия, логины и хеши паролей не могут быть пустыми или из одних пробелов.
  Логины и имена тегов уникальны с учётом регистра. Один тег можно добавить
  к нескольким задачам через `task_tags`.
- Команду с участниками или задачами удалить нельзя. Пользователя тоже
  нельзя удалить, пока он указан в `owner_id` какой-нибудь задачи.
- При удалении задачи или тега их привязки в `task_tags` удаляются сами.
  Если от задачи зависят другие, сначала убираем эти связи. Связи, по которым
  сама задача зависит от других, удаляются вместе с ней.
- `(7, 3)` в `task_dependencies` значит, что задача 7 зависит от задачи 3.
  Повторные связи и зависимость от самой себя запрещены. Циклы из нескольких
  задач будем проверять в C++.

Документация по [клиенту psql](https://www.postgresql.org/docs/18/app-psql.html)
и [ограничениям PostgreSQL](https://www.postgresql.org/docs/18/ddl-constraints.html).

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
│   ├── migrations/         # Версионные SQL-миграции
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
