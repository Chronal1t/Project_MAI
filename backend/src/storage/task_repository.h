#pragma once

#include "postgres_connection.h"

#include <optional>
#include <string>
#include <vector>

namespace storage
{

// Поля для создания задачи. ID и начальный статус назначает база
struct NewTask
{
    int ownerId = 0;
    int teamId = 0;
    std::string name;
    int priority = 5;
    std::string deadline;
};

// Задача, считанная из базы
struct StoredTask
{
    int id;
    int ownerId = 0;
    int teamId = 0;
    std::string name;
    int priority;
    bool status;
    std::string deadline;
};

int createTask(PGconn& connection, const NewTask& task);

// Если строки нет, возвращаем std::nullopt. Ошибка запроса даёт исключение
std::optional<StoredTask> findTaskById(PGconn& connection, int id);

// Личные задачи пользователя и командные, которые он взял
std::vector<StoredTask> findTasksByOwnerId(PGconn& connection, int ownerId);

// Только личные задачи пользователя, без задач команды
std::vector<StoredTask> findPersonalTasksByOwnerId(PGconn& connection, int ownerId);

// Все задачи команды, в том числе без исполнителя
std::vector<StoredTask> findTasksByTeamId(PGconn& connection, int teamId);

// Меняем название, приоритет и срок личной задачи владельца
std::optional<StoredTask> updatePersonalTask(PGconn& connection, int id, int ownerId,
    const std::string& name, int priority, const std::string& deadline);

// Меняем название, приоритет и срок задачи в указанной команде
std::optional<StoredTask> updateTeamTask(PGconn& connection, int id, int teamId,
    const std::string& name, int priority, const std::string& deadline);

// Результат удаления. Другие ошибки базы передаём как исключения
enum class DeleteResult
{
    Deleted,
    NotFound,
    HasDependencies
};

// Удаляем задачу и её связи вместе. В открытой транзакции используем точку сохранения
DeleteResult deletePersonalTask(PGconn& connection, int id, int ownerId);
DeleteResult deleteTeamTask(PGconn& connection, int id, int teamId);

enum class StatusResult
{
    Updated,
    Unchanged,
    NotFound,
    Blocked,
    CompletedDependent
};

// Задачу возвращаем при Updated или Unchanged
struct StatusChangeResult
{
    StatusResult result;
    std::optional<StoredTask> task;
};

// Смена статуса выполняется в READ COMMITTED. В открытой транзакции блокировка остаётся до её завершения
StatusChangeResult setPersonalTaskStatus(PGconn& connection, int id, int ownerId, bool status);
StatusChangeResult setTeamTaskStatus(PGconn& connection, int id, int teamId, bool status);

enum class AssignResult
{
    Updated,
    NotFound,
    NotTeamMember
};

struct AssignTaskResult
{
    AssignResult result;
    std::optional<StoredTask> task;
};

// Нулевой ownerId снимает исполнителя. Назначение выполняется в READ COMMITTED
AssignTaskResult assignTeamTask(PGconn& connection, int id, int teamId, int ownerId);

} // namespace storage
