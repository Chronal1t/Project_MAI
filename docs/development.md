# Запуск проекта

Учебный проект по управлению задачами и командной работе. Сервер пишем на C++17. PostgreSQL запускается в Docker.

Основные команды выполняются в PowerShell из корня репозитория `Project_MAI`.
Для базы нужен Docker Desktop с Linux-контейнерами. Для основного сервера нужен GCC/MinGW-w64 с C++17. CMake 3.21+, Visual Studio 2022 и vcpkg пока используются для альтернативной сборки модуля PostgreSQL.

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

### Миграция 002. Приоритет от 1 до 5

На новой базе применяем `001`, затем `002`. Если в журнале уже есть `001`,
переходим сразу к `002`. Если есть обе версии, повторно их не запускаем.

Перед `002` смотрим, есть ли задачи с приоритетом вне диапазона `1–5`.

```powershell
docker compose exec -T postgres psql -X -U taskmanager_admin -d taskmanager -c "SELECT id, priority FROM public.tasks WHERE priority NOT BETWEEN 1 AND 5;"
```

Если запрос вернул строки, согласовываем новые приоритеты этих задач перед
применением. Миграция сама данные не меняет. Если остался хотя бы один ноль,
PostgreSQL откатит и замену ограничения, и запись версии `2`.

```powershell
$postgresContainerId = docker compose ps -q postgres
docker cp .\backend\migrations\002_priority_range.sql "${postgresContainerId}:/tmp/002_priority_range.sql"
if ($LASTEXITCODE -ne 0) { throw 'Не удалось скопировать миграцию 002.' }
docker compose exec -T postgres psql -X --set=ON_ERROR_STOP=1 -U taskmanager_admin -d taskmanager --file=/tmp/002_priority_range.sql
if ($LASTEXITCODE -ne 0) { throw 'Миграция 002 не применена.' }
```

В журнале появится версия `2`. Прежнюю миграцию 001 не изменяем.

### Миграция 003. Соль пароля

После `001` и `002` применяем `003_password_salt.sql`, если её ещё нет в журнале.
Существующие хеши сохраняются, у старых пользователей соль остаётся `NULL`.
Новые пользователи через `createUser` записываются с солью и хешем по 64 символа hex
(32 байта каждое значение, цифры и строчные буквы a–f).

```powershell
$postgresContainerId = docker compose ps -q postgres
if ($LASTEXITCODE -ne 0 -or -not $postgresContainerId) { throw 'Сервис postgres не запущен.' }
docker cp .\backend\migrations\003_password_salt.sql "${postgresContainerId}:/tmp/003_password_salt.sql"
if ($LASTEXITCODE -ne 0) { throw 'Не удалось скопировать миграцию 003.' }
docker compose exec -T postgres psql -X --set=ON_ERROR_STOP=1 -U taskmanager_admin -d taskmanager --file=/tmp/003_password_salt.sql
if ($LASTEXITCODE -ne 0) { throw 'Миграция 003 не применена.' }
```

### Миграции 004 и 005. Коды команд и области тегов

После `003` применяем `004_team_code.sql`, затем `005_tag_scopes.sql`,
пропуская версии, которые уже есть в журнале. `004` добавляет уникальный
код вступления в команду, а `005` разделяет теги на личные и командные.

Если теги уже существуют, `005` определяет их область по связанным задачам.
ID и связи сохраняются. Если у тега нет связей, они ведут в разные области
или внутри одной области совпадают имена без учёта регистра, миграция
останавливается и откатывается. Такие данные сначала нужно согласовать,
а не удалять автоматически.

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
    docker exec $migrationTestContainer psql -X --set=ON_ERROR_STOP=1 -U migration_test -d taskmanager_migration_test --file=/tmp/migrations/002_priority_range.sql
    if ($LASTEXITCODE -ne 0) { throw 'Ошибка тестового применения 002.' }
    docker exec $migrationTestContainer psql -X --set=ON_ERROR_STOP=1 -U migration_test -d taskmanager_migration_test --file=/tmp/migrations/003_password_salt.sql
    if ($LASTEXITCODE -ne 0) { throw 'Ошибка тестового применения 003.' }
    docker exec $migrationTestContainer psql -X --set=ON_ERROR_STOP=1 -U migration_test -d taskmanager_migration_test --file=/tmp/migrations/004_team_code.sql
    if ($LASTEXITCODE -ne 0) { throw 'Ошибка тестового применения 004.' }
    docker exec $migrationTestContainer psql -X --set=ON_ERROR_STOP=1 -U migration_test -d taskmanager_migration_test --file=/tmp/migrations/005_tag_scopes.sql
    if ($LASTEXITCODE -ne 0) { throw 'Ошибка тестового применения 005.' }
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
- В слое хранения C++ отсутствующий `ownerId` или `teamId` обозначается нулём,
  а срок без даты хранится как пустая строка. На границе базы эти значения
  превращаются в `NULL` и обратно. `findTaskById` возвращает `std::nullopt`,
  если самой задачи нет.
- После `002` приоритет — целое число от `1` до `5`. `1` — самый высокий,
  `5` — самый низкий. Если в `NewTask` приоритет не задан, используется `5`.
  Статус новой задачи по умолчанию `false`, у выполненной он `true`.
- Названия, логины и хеши паролей не могут быть пустыми или из одних пробелов.
  Логины уникальны. После `005` имена тегов уникальны внутри личной или
  командной области без учёта регистра русских и английских букв и крайних
  пробелов. Один тег можно добавить к нескольким задачам той же области
  через `task_tags`. При удалении команды её теги удаляются вместе со связями.
- Команду с участниками или задачами удалить нельзя. Пользователя тоже
  нельзя удалить, пока он указан в `owner_id` какой-нибудь задачи.
- При удалении задачи хранилище сначала снимает зависимости других задач от неё.
  PostgreSQL сам удаляет связи, по которым эта задача зависит от других, и её
  привязки тегов. Если удаление не прошло, изменения откатываются вместе.
  При удалении тега база тоже убирает его привязки к задачам.
- `(7, 3)` в `task_dependencies` значит, что задача 7 зависит от задачи 3.
  Повторные связи и зависимость от самой себя запрещены. В хранилище
  запрещаем связи разных областей, проверяем циклы обходом графа в C++ и
  не разрешаем выполненной задаче зависеть от невыполненной.

Документация по [клиенту psql](https://www.postgresql.org/docs/18/app-psql.html)
и [ограничениям PostgreSQL](https://www.postgresql.org/docs/18/ddl-constraints.html).

## Альтернативная сборка C++ (CMake/MSVC, пока сохраняется)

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
`backend/build/Release`. Там должны появиться `taskmanager.exe` и библиотека `task_storage.lib`. Windows-сборку обновлённого CMake необходимо проверить отдельно. HTTP-сервер пока не использует библиотеку хранения.

Служебные файлы сборки vcpkg находятся в `%TEMP%/taskmanager-vcpkg`.
Так удалось собрать OpenSSL при расположении проекта в папке с кириллицей.
Установленные для проекта пакеты находятся в `backend/build/vcpkg_installed`.

## Запуск альтернативной сборки HTTP-сервера

Из корня репозитория переходим в `backend` и запускаем собранный сервер.
Из этого каталога сервер сможет найти файлы в `frontend`.

```powershell
Set-Location backend
.\build\Release\taskmanager.exe
```

После запуска страница доступна по адресу [http://localhost:8080](http://localhost:8080).

## Основная сборка через GCC/MinGW-w64

Из корня репозитория в обычном PowerShell:

```powershell
.\backend\build.bat
.\backend\run.bat
```

Или одной командой `.\backend\dev.bat`. Для этой сборки CMake, SQLite, PostgreSQL и Docker не требуются. BAT сам переходит в каталог `backend`. При изменении C++ сначала остановите сервер Ctrl+C, затем пересоберите. При изменении HTML/CSS/JS достаточно обновить страницу.

## Модульные тесты

```powershell
.\backend\test.bat
```

Сервер для модульных тестов не нужен. Исполняемые файлы тестов находятся в игнорируемом `backend/build/tests/`. Для проверок настоящего HTTP-сервера сначала запустите `dev.bat`, затем во втором терминале выполните `.\backend\tests\http_smoke.ps1`. Тест создаёт и удаляет только собственную задачу. Можно также вручную отправить запросы из `docs/api.md` через curl.exe.

## Папки проекта

```text
Project_MAI/
├── backend/
│   ├── src/                # Сервер, контроллеры, модели и storage/
│   ├── migrations/         # Версионные SQL-миграции
│   ├── tests/              # Модульные тесты
│   ├── build/              # Генерируется локально, не отслеживается
│   ├── build.bat
│   ├── run.bat
│   ├── dev.bat
│   └── test.bat
├── frontend/
├── docs/
├── .vscode/tasks.json
├── CMakeLists.txt          # Временно сохраняется
├── CMakePresets.json
├── vcpkg.json
├── compose.yaml
├── .env.example
├── .gitignore
└── README.md
```

Локальные `.env`, `.secrets/`, исполняемые файлы и каталоги сборки не добавляются в Git.
