#pragma once

#include "postgres_connection.h"
#include "storage_scope.h"

#include "array_list.h"

namespace storage
{

// Задача taskId зависит от задачи dependsOnId
struct TaskDependency
{
    int taskId;
    int dependsOnId;
};

enum class DependencyResult
{
    Added,
    AlreadyExists,
    NotFound,
    SelfDependency,
    Cycle,
    CompletedTaskDependency
};

// Обе задачи должны находиться в указанной области
DependencyResult addTaskDependency(PGconn& connection, const TaskScope& scope,
    int taskId, int dependsOnId);
bool removeTaskDependency(PGconn& connection, const TaskScope& scope,
    int taskId, int dependsOnId);
ArrayList<TaskDependency> listTaskDependencies(PGconn& connection, const TaskScope& scope);

} // namespace storage
