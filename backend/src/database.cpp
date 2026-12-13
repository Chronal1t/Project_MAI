#include "database.h"
#ifdef TASKMANAGER_POSTGRES
#include "storage/storage_internal.h"
#include "tags.h"
#include "graph.h"
#include <cstdlib>
#include <limits>
#include <stdexcept>
namespace database {
namespace {
thread_local PGconn* current = nullptr;
const char* passwordPath() {
    const char* path = std::getenv("TASKMANAGER_PASSWORD_FILE");
    if (path && *path) return path;
    return "../.secrets/postgres_password.txt";
}
}
PGconn& connection() {
    if (!current) throw std::logic_error("No request database connection");
    return *current;
}
Request::Request(bool readOnly) : handle(storage::openPostgres(passwordPath(), "taskmanager")) {
    storage::detail::command(*handle, "BEGIN ISOLATION LEVEL READ COMMITTED");
    storage::detail::command(*handle, "SET LOCAL lock_timeout = '10s'");
    storage::detail::command(*handle, "SET LOCAL statement_timeout = '30s'");
    // Читатели работают параллельно; изменения графа и членства согласованы с репозиториями.
    if (readOnly) storage::detail::query(*handle, "SELECT pg_advisory_xact_lock_shared(304, 1)");
    else storage::detail::lockGraph(*handle);
    current = handle.get();
}
Request::~Request() {
    current = nullptr;
    if (!finished) PQclear(PQexec(handle.get(), "ROLLBACK"));
}
void Request::commit() {
    storage::detail::command(*handle, "COMMIT"); finished = true;
}
void checkDatabase() {
    Request req(true);
    auto result = storage::detail::query(connection(), "SELECT count(*) FROM public.schema_migrations WHERE version BETWEEN 1 AND 5");
    if (std::string(PQgetvalue(result.get(), 0, 0)) != "5") throw std::runtime_error("Apply migrations 001-005 first");
    req.commit();
}
storage::TaskScope scope() {
    auto team = currentTeamId();
    if (team) return {0, *team};
    return {currentOwnerId(), 0};
}
Task toTask(const storage::StoredTask& row) {
    Task task{};
    task.id = row.id; task.name = row.name; task.priority = row.priority; task.status = row.status;
    if (row.ownerId) task.ownerId = row.ownerId;
    if (row.teamId) task.teamId = row.teamId;
    if (!row.deadline.empty()) task.deadline = row.deadline;
    return task;
}
void loadWorkspace() {
    auto area = scope();
    auto rows = area.teamId ? storage::findTasksByTeamId(connection(), area.teamId) : storage::findPersonalTasksByOwnerId(connection(), area.ownerId);
    if (rows.size() > MAX_TASKS || !reserveTasks(static_cast<int>(rows.size()))) throw std::runtime_error("Task limit exceeded in database");
    taskCount = 0; nextId = 1;
    for (const auto& row : rows) tasks[taskCount++] = toTask(row);
    // Временные ID импорта не пересекаются с ID текущей области.
    for (int i = 0; i < taskCount; ++i) {
        if (tasks[i].id >= nextId) {
            if (tasks[i].id == std::numeric_limits<int>::max()) throw std::runtime_error("ID limit reached");
            nextId = tasks[i].id + 1;
        }
    }
    loadDatabaseTags(); loadDatabaseDependencies();
}
}
#endif
