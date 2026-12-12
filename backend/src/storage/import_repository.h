#pragma once

#include "postgres_connection.h"
#include "storage_scope.h"

#include <string>
#include <vector>

namespace storage
{

// ID из файла нужен только для связывания импортируемых задач
struct ImportTask
{
    int sourceId = 0;
    std::string name;
    int priority = 5;
    bool status = false;
    std::string deadline;
    std::vector<std::string> tags;
    std::vector<int> dependsOnIds;
};

struct TaskImportResult
{
    bool success;
    int record; // Номер записи с ошибкой, начиная с 1
    std::string message;
    std::vector<int> taskIds;
};

// При отказе откатываем весь импорт. Ошибки базы передаём как исключения
TaskImportResult importTasks(PGconn& connection, const TaskScope& scope,
    const std::vector<ImportTask>& tasks);

} // namespace storage
