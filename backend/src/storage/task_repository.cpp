#include "task_repository.h"

#include <stdexcept>
#include <string>

namespace storage
{
namespace
{

using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

QueryResult query(PGconn& connection, const char* sql, int parameterCount,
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
    if (PQresultStatus(result.get()) != PGRES_TUPLES_OK)
    {
        throw std::runtime_error(PQresultErrorMessage(result.get()));
    }
    return result;
}

// Преобразование текстового числа из первой строки результата
int readInt(const PGresult* result, int column)
{
    const std::string text = PQgetvalue(result, 0, column);
    std::size_t position = 0;
    const int value = std::stoi(text, &position);
    if (position != text.size())
    {
        throw std::runtime_error("Expected an integer in the PostgreSQL result.");
    }
    return value;
}

// Ноль в C++ означает, что в базе ID не задан
int readId(const PGresult* result, int column)
{
    if (PQgetisnull(result, 0, column))
    {
        return 0;
    }
    return readInt(result, column);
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
    return readInt(result.get(), 0);
}

// Чтение задачи по ID
std::optional<StoredTask> findTaskById(PGconn& connection, int id)
{
    const std::string taskId = std::to_string(id);
    const char* parameters[] = {taskId.c_str()};
    const char* sql = "SELECT id, owner_id, team_id, name, priority, status, deadline FROM public.tasks WHERE id = $1";
    QueryResult result = query(connection, sql, 1, parameters);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }

    // PostgreSQL возвращает BOOLEAN в текстовом виде как t или f
    const std::string status = PQgetvalue(result.get(), 0, 5);
    if (status != "t" && status != "f")
    {
        throw std::runtime_error("Expected a boolean in the PostgreSQL result.");
    }

    // Заполняем поля по порядку столбцов в SELECT
    StoredTask task;
    task.id = readInt(result.get(), 0);
    task.ownerId = readId(result.get(), 1);
    task.teamId = readId(result.get(), 2);
    task.name = PQgetvalue(result.get(), 0, 3);
    task.priority = readInt(result.get(), 4);
    task.status = (status == "t");
    if (!PQgetisnull(result.get(), 0, 6))
    {
        task.deadline = PQgetvalue(result.get(), 0, 6);
    }
    return task;
}

} // namespace storage
