#include "dependency_repository.h"
#include "storage_internal.h"
#include "../algorithms/sort/Addition.h"

#include <stdexcept>
#include <string>
#include <unordered_map>

namespace storage
{
namespace
{

void validateTaskIds(int taskId, int dependsOnId)
{
    if (taskId <= 0 || dependsOnId <= 0)
    {
        throw std::invalid_argument("Task IDs must be positive.");
    }
}

// Собираем матрицу смежности с новой связью для алгоритма Олега
bool createsCycle(const ArrayList<TaskDependency>& dependencies, int taskId, int dependsOnId)
{
    std::unordered_map<int, int> indices;
    indices.emplace(taskId, 0);
    indices.emplace(dependsOnId, 1);
    for (const TaskDependency& dependency : dependencies)
    {
        indices.emplace(dependency.taskId, static_cast<int>(indices.size()));
        indices.emplace(dependency.dependsOnId, static_cast<int>(indices.size()));
    }

    int size = static_cast<int>(indices.size());
    if (size <= 1000) {
        std::unique_ptr<int[]> matrix(new int[static_cast<std::size_t>(size) * size]{});
        std::unique_ptr<int*[]> rows(new int*[size]);
        for (int i = 0; i < size; ++i) rows[i] = matrix.get() + static_cast<std::size_t>(i) * size;
        for (const TaskDependency& edge : dependencies) rows[indices.at(edge.taskId)][indices.at(edge.dependsOnId)] = 1;
        rows[indices.at(taskId)][indices.at(dependsOnId)] = 1;
        return Addit(rows.get(), size);
    }
    // Существующий граф ацикличен. Новое ребро образует цикл, если уже есть обратный путь.
    std::unique_ptr<int[]> head(new int[size]);
    std::unique_ptr<int[]> to(new int[dependencies.size()]);
    std::unique_ptr<int[]> next(new int[dependencies.size()]);
    for (int i = 0; i < size; ++i) head[i] = -1;
    int count = 0;
    for (const TaskDependency& edge : dependencies) {
        int a = indices.at(edge.taskId);
        to[count] = indices.at(edge.dependsOnId);
        next[count] = head[a]; head[a] = count++;
    }
    std::unique_ptr<bool[]> visited(new bool[size]{});
    std::unique_ptr<int[]> stack(new int[size]);
    int top = 0, target = indices.at(taskId), start = indices.at(dependsOnId);
    stack[top++] = start; visited[start] = true;
    while (top > 0) {
        int v = stack[--top];
        if (v == target) return true;
        for (int e = head[v]; e != -1; e = next[e]) {
            if (!visited[to[e]]) { visited[to[e]] = true; stack[top++] = to[e]; }
        }
    }
    return false;
}

} // namespace

ArrayList<TaskDependency> listTaskDependencies(PGconn& connection, const TaskScope& scope)
{
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {scopeText.c_str()};
    std::string sql = "SELECT d.task_id, d.depends_on_id FROM public.task_dependencies d "
                      "JOIN public.tasks t ON t.id = d.task_id "
                      "JOIN public.tasks p ON p.id = d.depends_on_id WHERE " +
                      detail::scopeCondition(scope, "t", 1) + " AND " +
                      detail::scopeCondition(scope, "p", 1) + " ORDER BY d.task_id, d.depends_on_id";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 1, parameters);

    ArrayList<TaskDependency> dependencies;
    for (int row = 0; row < PQntuples(result.get()); row++)
    {
        TaskDependency dependency;
        dependency.taskId = std::stoi(PQgetvalue(result.get(), row, 0));
        dependency.dependsOnId = std::stoi(PQgetvalue(result.get(), row, 1));
        dependencies.push_back(dependency);
    }
    return dependencies;
}

DependencyResult addTaskDependency(PGconn& connection, const TaskScope& scope,
    int taskId, int dependsOnId)
{
    validateTaskIds(taskId, dependsOnId);
    std::string taskText = std::to_string(taskId);
    std::string dependsOnText = std::to_string(dependsOnId);
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {taskText.c_str(), dependsOnText.c_str(), scopeText.c_str()};

    detail::Transaction transaction(connection);
    detail::lockGraph(connection);

    // Проверяем область и текущий статус обеих задач
    std::string sql = "SELECT t.status, p.status FROM public.tasks t CROSS JOIN public.tasks p "
                      "WHERE t.id = $1 AND p.id = $2 AND " +
                      detail::scopeCondition(scope, "t", 3) + " AND " +
                      detail::scopeCondition(scope, "p", 3) + " FOR UPDATE OF t, p";
    detail::QueryResult tasks = detail::query(connection, sql.c_str(), 3, parameters);
    if (PQntuples(tasks.get()) == 0)
    {
        transaction.finish();
        return DependencyResult::NotFound;
    }
    if (taskId == dependsOnId)
    {
        transaction.finish();
        return DependencyResult::SelfDependency;
    }

    detail::QueryResult existing = detail::query(connection,
        "SELECT 1 FROM public.task_dependencies WHERE task_id = $1 AND depends_on_id = $2",
        2, parameters);
    if (PQntuples(existing.get()) != 0)
    {
        transaction.finish();
        return DependencyResult::AlreadyExists;
    }

    bool status = std::string(PQgetvalue(tasks.get(), 0, 0)) == "t";
    bool prerequisiteStatus = std::string(PQgetvalue(tasks.get(), 0, 1)) == "t";
    if (status && !prerequisiteStatus)
    {
        transaction.finish();
        return DependencyResult::CompletedTaskDependency;
    }

    if (createsCycle(listTaskDependencies(connection, scope), taskId, dependsOnId))
    {
        transaction.finish();
        return DependencyResult::Cycle;
    }

    detail::QueryResult result = detail::query(connection,
        "INSERT INTO public.task_dependencies (task_id, depends_on_id) VALUES ($1, $2) "
        "ON CONFLICT (task_id, depends_on_id) DO NOTHING RETURNING task_id",
        2, parameters);
    bool added = PQntuples(result.get()) != 0;
    transaction.finish();
    return added ? DependencyResult::Added : DependencyResult::AlreadyExists;
}

bool removeTaskDependency(PGconn& connection, const TaskScope& scope,
    int taskId, int dependsOnId)
{
    validateTaskIds(taskId, dependsOnId);
    std::string taskText = std::to_string(taskId);
    std::string dependsOnText = std::to_string(dependsOnId);
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {taskText.c_str(), dependsOnText.c_str(), scopeText.c_str()};

    detail::Transaction transaction(connection);
    detail::lockGraph(connection);

    // Удаляем связь только в том случае, если обе задачи находятся в нужной области
    std::string sql = "DELETE FROM public.task_dependencies d USING public.tasks t, public.tasks p "
                      "WHERE d.task_id = t.id AND d.depends_on_id = p.id "
                      "AND d.task_id = $1 AND d.depends_on_id = $2 AND " +
                      detail::scopeCondition(scope, "t", 3) + " AND " +
                      detail::scopeCondition(scope, "p", 3) + " RETURNING d.task_id";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 3, parameters);
    bool removed = PQntuples(result.get()) != 0;
    transaction.finish();
    return removed;
}

} // namespace storage
