#pragma once

#include "postgres_connection.h"

#include <optional>
#include <string>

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

} // namespace storage
