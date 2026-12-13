#include "task_repository.h"

#include <stdexcept>
#include <string>

namespace storage
{
namespace
{

using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

QueryResult executeQuery(PGconn& connection, const char* sql, int parameterCount,
                         const char* const* parameters)
{
    // Отправляем SQL и значения отдельно. Входные значения и результат передаются как текст
    PGresult* response = PQexecParams(&connection, sql, parameterCount, nullptr,
                                     parameters, nullptr, nullptr, 0);
    QueryResult result(response, &PQclear);
    if (!result)
    {
        throw std::runtime_error(PQerrorMessage(&connection));
    }
    return result;
}

QueryResult query(PGconn& connection, const char* sql, int parameterCount,
                  const char* const* parameters)
{
    QueryResult result = executeQuery(connection, sql, parameterCount, parameters);
    if (PQresultStatus(result.get()) != PGRES_TUPLES_OK)
    {
        throw std::runtime_error(PQresultErrorMessage(result.get()));
    }
    return result;
}

void executeCommand(PGconn& connection, const char* sql, int parameterCount = 0,
                    const char* const* parameters = nullptr)
{
    QueryResult result = executeQuery(connection, sql, parameterCount, parameters);
    if (PQresultStatus(result.get()) != PGRES_COMMAND_OK)
    {
        throw std::runtime_error(PQresultErrorMessage(result.get()));
    }
}

class TaskTransaction
{
public:
    explicit TaskTransaction(PGconn& connection) : connection(connection)
    {
        const PGTransactionStatusType status = PQtransactionStatus(&connection);
        if (status != PQTRANS_IDLE && status != PQTRANS_INTRANS)
        {
            throw std::runtime_error("Cannot start task operation in the current transaction state.");
        }
        nested = (status == PQTRANS_INTRANS);
        executeCommand(connection, nested ? "SAVEPOINT task_repository_operation" : "BEGIN");
    }

    TaskTransaction(const TaskTransaction&) = delete;
    TaskTransaction& operator=(const TaskTransaction&) = delete;

    ~TaskTransaction()
    {
        if (!finished)
        {
            const char* rollback = nested
                ? "ROLLBACK TO SAVEPOINT task_repository_operation; RELEASE SAVEPOINT task_repository_operation"
                : "ROLLBACK";
            PQclear(PQexec(&connection, rollback));
        }
    }

    void finish()
    {
        executeCommand(connection, nested ? "RELEASE SAVEPOINT task_repository_operation" : "COMMIT");
        finished = true;
    }

private:
    PGconn& connection;
    bool nested = false;
    bool finished = false;
};

// Берём одну блокировку до чтения графа и до блокировок отдельных задач
// При добавлении или удалении зависимостей нужно брать эту же блокировку первой
// При изменении членства в команде тоже берём её до блокировки пользователя или задачи
void lockTaskGraph(PGconn& connection)
{
    query(connection, "SELECT pg_advisory_xact_lock(304, 1)", 0, nullptr);
}

// Преобразование текстового числа из выбранной строки результата
int readInt(const PGresult* result, int row, int column)
{
    const std::string text = PQgetvalue(result, row, column);
    std::size_t position = 0;
    const int value = std::stoi(text, &position);
    if (position != text.size())
    {
        throw std::runtime_error("Expected an integer in the PostgreSQL result.");
    }
    return value;
}

// Ноль в C++ означает, что в базе ID не задан
int readId(const PGresult* result, int row, int column)
{
    if (PQgetisnull(result, row, column))
    {
        return 0;
    }
    return readInt(result, row, column);
}

// Один порядок столбцов для чтения задачи по ID и для списков
QueryResult selectTasks(PGconn& connection, const char* condition, int id)
{
    const std::string idText = std::to_string(id);
    const char* parameters[] = {idText.c_str()};
    std::string sql = "SELECT id, owner_id, team_id, name, priority, status, deadline "
                      "FROM public.tasks WHERE ";
    sql += condition;
    sql += " ORDER BY id";
    return query(connection, sql.c_str(), 1, parameters);
}

StoredTask readTask(const PGresult* result, int row)
{
    // PostgreSQL возвращает BOOLEAN в текстовом виде как t или f
    const std::string status = PQgetvalue(result, row, 5);
    if (status != "t" && status != "f")
    {
        throw std::runtime_error("Expected a boolean in the PostgreSQL result.");
    }

    StoredTask task;
    task.id = readInt(result, row, 0);
    task.ownerId = readId(result, row, 1);
    task.teamId = readId(result, row, 2);
    task.name = PQgetvalue(result, row, 3);
    task.priority = readInt(result, row, 4);
    task.status = (status == "t");
    if (!PQgetisnull(result, row, 6))
    {
        task.deadline = PQgetvalue(result, row, 6);
    }
    return task;
}

ArrayList<StoredTask> findTasks(PGconn& connection, const char* condition, int id)
{
    if (id <= 0)
    {
        throw std::invalid_argument("Task list owner or team ID must be positive.");
    }

    QueryResult result = selectTasks(connection, condition, id);
    const int count = PQntuples(result.get());
    ArrayList<StoredTask> tasks;
    tasks.reserve(static_cast<std::size_t>(count));
    for (int row = 0; row < count; ++row)
    {
        tasks.push_back(readTask(result.get(), row));
    }
    return tasks;
}

// Редактирование задачи с проверкой её принадлежности в самом запросе
std::optional<StoredTask> updateTask(PGconn& connection, int id, int scopeId,
    const std::string& name, int priority, const std::string& deadline, const char* condition)
{
    if (id <= 0 || scopeId <= 0)
    {
        throw std::invalid_argument("Task and workspace IDs must be positive.");
    }
    if (name.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        throw std::invalid_argument("Task name must not be blank.");
    }
    if (priority < 1 || priority > 5)
    {
        throw std::invalid_argument("Task priority must be between 1 and 5.");
    }
    if (name.find('\0') != std::string::npos || deadline.find('\0') != std::string::npos)
    {
        throw std::invalid_argument("Task text must not contain a null byte.");
    }
    if (!deadline.empty() && deadline.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        throw std::invalid_argument("Task deadline must be empty or contain a value.");
    }

    const std::string idText = std::to_string(id);
    const std::string scopeText = std::to_string(scopeId);
    const std::string priorityText = std::to_string(priority);
    const char* parameters[] = {name.c_str(), priorityText.c_str(), nullptr, idText.c_str(), scopeText.c_str()};
    if (!deadline.empty())
    {
        parameters[2] = deadline.c_str();
    }

    // Меняем только три поля и возвращаем обновлённую строку
    std::string sql = "UPDATE public.tasks SET name = $1, priority = $2, deadline = $3 WHERE id = $4 AND ";
    sql += condition;
    sql += " RETURNING id, owner_id, team_id, name, priority, status, deadline";
    QueryResult result = query(connection, sql.c_str(), 5, parameters);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }
    return readTask(result.get(), 0);
}

// Удаляем задачу только из указанной области
DeleteResult deleteTask(PGconn& connection, int id, int scopeId, const char* condition)
{
    if (id <= 0 || scopeId <= 0)
    {
        throw std::invalid_argument("Task and workspace IDs must be positive.");
    }

    const std::string idText = std::to_string(id);
    const std::string scopeText = std::to_string(scopeId);
    const char* parameters[] = {idText.c_str(), scopeText.c_str()};
    TaskTransaction transaction(connection);
    lockTaskGraph(connection);

    // Проверяем область и блокируем строку до удаления связей
    std::string lockSql = "SELECT id FROM public.tasks WHERE id = $1 AND ";
    lockSql += condition;
    lockSql += " FOR UPDATE";
    QueryResult locked = query(connection, lockSql.c_str(), 2, parameters);
    if (PQntuples(locked.get()) == 0)
    {
        transaction.finish();
        return DeleteResult::NotFound;
    }

    // Связи, где задача нужна другим, снимаем явно. Остальные связи убирает каскад
    executeCommand(connection, "DELETE FROM public.task_dependencies WHERE depends_on_id = $1",
                   1, parameters);
    QueryResult result = executeQuery(connection,
        "DELETE FROM public.tasks WHERE id = $1 RETURNING id", 1, parameters);
    if (PQresultStatus(result.get()) == PGRES_TUPLES_OK)
    {
        if (PQntuples(result.get()) != 1)
        {
            throw std::runtime_error("Expected to delete one locked task.");
        }
        transaction.finish();
        return DeleteResult::Deleted;
    }

    // Редкий конфликт внешнего ключа откатывает и снятие связей
    const char* code = PQresultErrorField(result.get(), PG_DIAG_SQLSTATE);
    const char* constraint = PQresultErrorField(result.get(), PG_DIAG_CONSTRAINT_NAME);
    if (code && constraint &&
        (std::string(code) == "23001" || std::string(code) == "23503") &&
        std::string(constraint) == "task_dependencies_prerequisite_fk")
    {
        return DeleteResult::HasDependencies;
    }
    throw std::runtime_error(PQresultErrorMessage(result.get()));
}

StatusChangeResult setTaskStatus(PGconn& connection, int id, int scopeId, bool status,
    const char* condition)
{
    if (id <= 0 || scopeId <= 0)
    {
        throw std::invalid_argument("Task and workspace IDs must be positive.");
    }

    TaskTransaction transaction(connection);
    QueryResult isolation = query(connection, "SHOW transaction_isolation", 0, nullptr);
    if (std::string(PQgetvalue(isolation.get(), 0, 0)) != "read committed")
    {
        throw std::runtime_error("Task status changes require READ COMMITTED.");
    }
    lockTaskGraph(connection);

    const std::string idText = std::to_string(id);
    const std::string scopeText = std::to_string(scopeId);
    const char* parameters[] = {idText.c_str(), scopeText.c_str(), status ? "true" : "false"};

    // Проверяем область и читаем текущий статус после получения блокировки графа
    std::string selectSql = "SELECT id, owner_id, team_id, name, priority, status, deadline "
                            "FROM public.tasks WHERE id = $1 AND ";
    selectSql += condition;
    selectSql += " FOR UPDATE";
    QueryResult selected = query(connection, selectSql.c_str(), 2, parameters);
    if (PQntuples(selected.get()) == 0)
    {
        transaction.finish();
        return {StatusResult::NotFound, std::nullopt};
    }

    StoredTask task = readTask(selected.get(), 0);
    if (task.status == status)
    {
        transaction.finish();
        return {StatusResult::Unchanged, task};
    }

    // Для выполнения ищем невыполненную зависимость, для возврата — выполненную зависимую задачу
    const char* dependencySql;
    if (status)
    {
        dependencySql = "SELECT 1 FROM public.task_dependencies d "
                        "JOIN public.tasks t ON t.id = d.depends_on_id "
                        "WHERE d.task_id = $1 AND t.status = FALSE LIMIT 1";
    }
    else
    {
        dependencySql = "SELECT 1 FROM public.task_dependencies d "
                        "JOIN public.tasks t ON t.id = d.task_id "
                        "WHERE d.depends_on_id = $1 AND t.status = TRUE LIMIT 1";
    }
    QueryResult dependencies = query(connection, dependencySql, 1, parameters);
    if (PQntuples(dependencies.get()) != 0)
    {
        transaction.finish();
        return {status ? StatusResult::Blocked : StatusResult::CompletedDependent, std::nullopt};
    }

    std::string sql = "UPDATE public.tasks SET status = $3 WHERE id = $1 AND ";
    sql += condition;
    sql += " RETURNING id, owner_id, team_id, name, priority, status, deadline";
    QueryResult result = query(connection, sql.c_str(), 3, parameters);
    if (PQntuples(result.get()) != 1)
    {
        throw std::runtime_error("Expected to update one locked task.");
    }
    task = readTask(result.get(), 0);
    transaction.finish();
    return {StatusResult::Updated, task};
}

} // namespace

// Добавление задачи и получение её ID
int createTask(PGconn& connection, const NewTask& task)
{
    if (task.priority < 1 || task.priority > 5)
    {
        throw std::invalid_argument("Task priority must be between 1 and 5.");
    }
    if (task.ownerId < 0 || task.teamId < 0)
    {
        throw std::invalid_argument("Task owner and team IDs cannot be negative.");
    }
    if (task.ownerId == 0 && task.teamId == 0)
    {
        throw std::invalid_argument("Task must have an owner or a team.");
    }

    // Текстовые параметры libpq заканчиваются нулевым байтом
    if (task.name.find('\0') != std::string::npos ||
        task.deadline.find('\0') != std::string::npos)
    {
        throw std::invalid_argument("Task text must not contain a null byte.");
    }

    std::string ownerId;
    std::string teamId;
    const std::string priority = std::to_string(task.priority);

    // Значения перечислены в порядке $1, $2 и так далее. nullptr означает SQL NULL
    const char* parameters[] = {nullptr, nullptr, task.name.c_str(), priority.c_str(), nullptr};
    if (task.ownerId != 0)
    {
        ownerId = std::to_string(task.ownerId);
        parameters[0] = ownerId.c_str();
    }
    if (task.teamId != 0)
    {
        teamId = std::to_string(task.teamId);
        parameters[1] = teamId.c_str();
    }
    if (!task.deadline.empty())
    {
        parameters[4] = task.deadline.c_str();
    }

    const char* sql = "INSERT INTO public.tasks (owner_id, team_id, name, priority, deadline) "
                      "VALUES ($1, $2, $3, $4, $5) RETURNING id";
    QueryResult result = query(connection, sql, 5, parameters);
    if (PQntuples(result.get()) != 1)
    {
        throw std::runtime_error("INSERT did not return the task ID.");
    }
    return readInt(result.get(), 0, 0);
}

// Чтение задачи по ID
std::optional<StoredTask> findTaskById(PGconn& connection, int id)
{
    QueryResult result = selectTasks(connection, "id = $1", id);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }

    return readTask(result.get(), 0);
}

ArrayList<StoredTask> findTasksByOwnerId(PGconn& connection, int ownerId)
{
    return findTasks(connection, "owner_id = $1", ownerId);
}

ArrayList<StoredTask> findPersonalTasksByOwnerId(PGconn& connection, int ownerId)
{
    return findTasks(connection, "owner_id = $1 AND team_id IS NULL", ownerId);
}

ArrayList<StoredTask> findTasksByTeamId(PGconn& connection, int teamId)
{
    return findTasks(connection, "team_id = $1", teamId);
}

std::optional<StoredTask> updatePersonalTask(PGconn& connection, int id, int ownerId,
    const std::string& name, int priority, const std::string& deadline)
{
    return updateTask(connection, id, ownerId, name, priority, deadline,
        "owner_id = $5 AND team_id IS NULL");
}

std::optional<StoredTask> updateTeamTask(PGconn& connection, int id, int teamId,
    const std::string& name, int priority, const std::string& deadline)
{
    return updateTask(connection, id, teamId, name, priority, deadline, "team_id = $5");
}

DeleteResult deletePersonalTask(PGconn& connection, int id, int ownerId)
{
    return deleteTask(connection, id, ownerId, "owner_id = $2 AND team_id IS NULL");
}

DeleteResult deleteTeamTask(PGconn& connection, int id, int teamId)
{
    return deleteTask(connection, id, teamId, "team_id = $2");
}

StatusChangeResult setPersonalTaskStatus(PGconn& connection, int id, int ownerId, bool status)
{
    return setTaskStatus(connection, id, ownerId, status, "owner_id = $2 AND team_id IS NULL");
}

StatusChangeResult setTeamTaskStatus(PGconn& connection, int id, int teamId, bool status)
{
    return setTaskStatus(connection, id, teamId, status, "team_id = $2");
}

// Назначение исполнителя командной задачи или снятие назначения
AssignTaskResult assignTeamTask(PGconn& connection, int id, int teamId, int ownerId)
{
    if (id <= 0 || teamId <= 0 || ownerId < 0)
    {
        throw std::invalid_argument("Invalid task, team or owner ID.");
    }

    TaskTransaction transaction(connection);
    QueryResult isolation = query(connection, "SHOW transaction_isolation", 0, nullptr);
    if (std::string(PQgetvalue(isolation.get(), 0, 0)) != "read committed")
    {
        throw std::runtime_error("Task assignment requires READ COMMITTED.");
    }
    lockTaskGraph(connection);

    const std::string idText = std::to_string(id);
    const std::string teamText = std::to_string(teamId);
    const std::string ownerText = std::to_string(ownerId);
    const char* parameters[] = {idText.c_str(), teamText.c_str(), nullptr};

    // Сначала проверяем область и блокируем найденную задачу
    QueryResult selected = query(connection,
        "SELECT id FROM public.tasks WHERE id = $1 AND team_id = $2 FOR UPDATE",
        2, parameters);
    if (PQntuples(selected.get()) == 0)
    {
        transaction.finish();
        return {AssignResult::NotFound, std::nullopt};
    }

    // Исполнитель должен состоять в той же команде, членство проверяем под блокировкой
    if (ownerId != 0)
    {
        const char* memberParameters[] = {ownerText.c_str(), teamText.c_str()};
        QueryResult member = query(connection,
            "SELECT id FROM public.users WHERE id = $1 AND team_id = $2 FOR UPDATE",
            2, memberParameters);
        if (PQntuples(member.get()) == 0)
        {
            transaction.finish();
            return {AssignResult::NotTeamMember, std::nullopt};
        }
        parameters[2] = ownerText.c_str();
    }

    // Если ownerId равен нулю, в параметре остаётся nullptr и база запишет NULL
    QueryResult result = query(connection,
        "UPDATE public.tasks SET owner_id = $3 WHERE id = $1 AND team_id = $2 "
        "RETURNING id, owner_id, team_id, name, priority, status, deadline",
        3, parameters);
    if (PQntuples(result.get()) != 1)
    {
        throw std::runtime_error("Expected to update one locked task.");
    }
    StoredTask task = readTask(result.get(), 0);
    transaction.finish();
    return {AssignResult::Updated, task};
}

} // namespace storage
