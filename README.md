# Task Manager

Учебная клиент-серверная система управления задачами и организации командной работы.

## Возможности

- CRUD задач, приоритеты, дедлайны, статусы, поиск, фильтрация и статистика.
- Линейный и бинарный поиск, QuickSort, InsertionSort, MergeSort, топ-N через сортировку и BST.
- Теги, зависимости, DFS, рекомендации и визуализация графа.
- Импорт и экспорт CSV/JSON; регистрация, личные и командные задачи, назначение исполнителей.
- PostgreSQL для постоянного хранения; многопоточный HTTP-сервер.

**Технологии:** C++17, WinSock2, стандартная библиотека C++, Windows BCrypt, PostgreSQL (libpq), HTML/CSS/JavaScript, Docker Compose. Веб-фреймворки не используются.

## Запуск (Windows / MinGW)

Требуются GCC/MinGW-w64 (`g++` в PATH), клиентская библиотека PostgreSQL `libpq` (заголовки, библиотека и DLL совместимой архитектуры), Docker Desktop с Compose. При необходимости задайте `PGROOT` — путь к каталогу клиента с `include`, `lib`, `bin`.

Из корня проекта в PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\backend\db-setup.ps1
.\backend\dev.bat
```

Сайт: http://localhost:8080. Данные сохраняются после перезапуска, активные сессии — до остановки сервера. Сервис БД и HTTP доступны только на локальном компьютере.

## Проверки

```powershell
.\backend\test.bat
.\backend\test-db.bat
.\backend\benchmark.bat
```

Тесты БД используют отдельную временную базу. Подробности настройки — [docs/development.md](docs/development.md).
