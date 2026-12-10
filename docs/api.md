# API — текущая реализация и план

Base URL: `http://localhost:8080`. Ответы API — JSON UTF-8. Ошибка имеет вид `{"error":"Invalid priority"}`. Пока нет авторизации; сервер предназначен только для локальной разработки.

## Реализованные маршруты

| Метод и путь | Параметры | Ответ |
|---|---|---|
| `GET /`, `GET /style.css` | — | HTML/CSS, 200 или 404 |
| `GET /api/tasks` | `q`, `status`, `priority` | 200 и массив задач |
| `POST /api/tasks` | `name`, `priority`, `deadline` | 201 и созданная задача |
| `GET /api/tasks/:id` | положительный ID | 200 и задача |
| `PUT /api/tasks/:id` | `name`, `priority`, `deadline` | 200 и обновлённая задача |
| `PATCH /api/tasks/:id/status` | `status=true` или `status=false` | 200 и обновлённая задача |
| `DELETE /api/tasks/:id` | положительный ID | 200 и `{"status":"ok"}` |

Ошибки: 400 — некорректные данные, 404 — задача/маршрут не найден, 409 — лимит задач, 415 — неподдерживаемый тип тела.
POST, PUT и PATCH принимают `application/x-www-form-urlencoded`. Пример POST: `name=Learn+C%2B%2B&priority=1&deadline=2028-02-29`.
PUT заменяет название, приоритет и дедлайн; пустой или отсутствующий дедлайн очищает дату. ID, владелец, команда и статус не изменяются через PUT. PATCH устанавливает переданный статус, а не инвертирует его.
GET применяет фильтры одновременно: `q` — регистрозависимый поиск по подстроке, `status` — `true` или `false`, `priority` — `1`–`5`. Пустые фильтры игнорируются. Некорректная кодировка и повторяющиеся ключи отклоняются.

Модель задачи соответствует полям и типам `storage::StoredTask`:

```json
{"id":1,"ownerId":1,"teamId":null,"name":"Купить молоко","priority":1,"status":false,"deadline":null}
```

Отсутствующие владелец, команда и дедлайн представлены `null`. Пока работаем локально без авторизации: `ownerId=1`, `teamId=null` назначаются сервером, а не клиентом. Реального пользователя в БД это не создаёт. После интеграции ID берётся из сессии. Имя 1–200 байтов UTF-8, без управляющих ASCII-символов и не только пробелы. Дедлайн — календарная дата `YYYY-MM-DD` или отсутствие значения. Приоритет 1–5, 1 — высший. Лимит — 1000 задач в памяти. HTTP/1.0 и HTTP/1.1, по одному запросу на соединение; `Transfer-Encoding` и `Expect` не поддерживаются. Заголовки ограничены 16 КиБ до разделителя, тело — 10 МиБ.

## Планируемый API (не реализован, контракт подлежит согласованию)

### Auth
POST /api/auth/register  { username, password, teamName }
  → 201 { token, user: { id, username, teamId } }
POST /api/auth/login     { username, password }
  → 200 { token, user: { id, username, teamId } }
POST /api/auth/logout    (Authorization: Bearer <token>) → 204
GET  /api/auth/me        (Authorization: Bearer <token>)
  → 200 { id, username, teamId }

### Расширение API задач (план)
GET /api/tasks — добавить фильтр по дедлайну, сортировку, топ-N и проверку доступа.
POST /api/tasks/import?format=csv|json — импорт файла.
GET /api/tasks/recommended — рекомендованный порядок.
При завершении задач проверять зависимости после интеграции графа.

### Dependencies
POST   /api/dependencies { fromId, toId }   (from зависит от to)
DELETE /api/dependencies { fromId, toId }
GET    /api/dependencies/graph → { nodes: [...], edges: [{from,to}] }
GET    /api/dependencies/cycles → { hasCycle, cycle? }

### Stats
GET /api/stats → { total, done, undone, byPriority: { "1": n, ... } }

### Task (структура по ТЗ + расширения)
{
  "id": 1,
  "name": "Купить молоко",
  "priority": 3,
  "status": false,
  "deadline": "2026-11-10",
  "tags": ["home"],
  "dependsOn": [2, 3],
  "teamId": 1,
  "ownerId": 5
}