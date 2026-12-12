#include "import_repository.h"
#include "dependency_repository.h"
#include "storage_internal.h"
#include "tag_repository.h"
#include "task_repository.h"

#include <unordered_map>

namespace storage
{
namespace
{

std::string dependencyError(DependencyResult result)
{
    switch (result)
    {
    case DependencyResult::AlreadyExists: return "Duplicate dependency.";
    case DependencyResult::NotFound: return "Dependency task not found.";
    case DependencyResult::SelfDependency: return "Task cannot depend on itself.";
    case DependencyResult::Cycle: return "Dependency creates a cycle.";
    case DependencyResult::CompletedTaskDependency: return "Completed task depends on an unfinished task.";
    default: return "Dependency could not be added.";
    }
}

} // namespace

TaskImportResult importTasks(PGconn& connection, const TaskScope& scope,
    const std::vector<ImportTask>& tasks)
{
    detail::scopeId(scope);
    detail::Transaction transaction(connection);
    detail::lockGraph(connection);

    std::unordered_map<int, int> ids;
    std::vector<int> taskIds;
    int record = 0;
    try
    {
        // Сначала создаём задачи и запоминаем соответствие ID из файла и базы
        for (const ImportTask& item : tasks)
        {
            record++;
            if (item.sourceId < 0 || (item.sourceId != 0 && ids.count(item.sourceId) != 0))
            {
                return {false, record, "Invalid or duplicate source ID.", {}};
            }

            NewTask task;
            task.ownerId = scope.ownerId;
            task.teamId = scope.teamId;
            task.name = item.name;
            task.priority = item.priority;
            task.deadline = item.deadline;
            int id = createTask(connection, task);
            taskIds.push_back(id);
            if (item.sourceId != 0)
            {
                ids[item.sourceId] = id;
            }

            // Выставляем конечный статус до создания зависимостей
            if (item.status)
            {
                StatusChangeResult result = scope.teamId == 0
                    ? setPersonalTaskStatus(connection, id, scope.ownerId, true)
                    : setTeamTaskStatus(connection, id, scope.teamId, true);
                if (result.result != StatusResult::Updated && result.result != StatusResult::Unchanged)
                {
                    return {false, record, "Task status could not be set.", {}};
                }
            }
        }

        // Тег с таким именем в этой области используем повторно
        record = 0;
        for (const ImportTask& item : tasks)
        {
            int id = taskIds[record++];
            for (const std::string& name : item.tags)
            {
                std::optional<int> tagId = createTag(connection, scope, name);
                if (!tagId)
                {
                    std::optional<StoredTag> tag = findTagByName(connection, scope, name);
                    if (!tag)
                    {
                        return {false, record, "Tag not found.", {}};
                    }
                    tagId = tag->id;
                }

                TagLinkResult result = addTaskTag(connection, scope, id, *tagId);
                if (result == TagLinkResult::NotFound)
                {
                    return {false, record, "Task or tag not found.", {}};
                }
            }
        }

        // Теперь связываем задачи по ID из файла, а не по старым ID базы
        record = 0;
        for (const ImportTask& item : tasks)
        {
            int id = taskIds[record++];
            for (int dependencyId : item.dependsOnIds)
            {
                auto dependency = ids.find(dependencyId);
                if (dependency == ids.end())
                {
                    return {false, record, "Unknown dependency source ID.", {}};
                }
                DependencyResult result = addTaskDependency(connection, scope, id, dependency->second);
                if (result != DependencyResult::Added)
                {
                    return {false, record, dependencyError(result), {}};
                }
            }
        }
    }
    catch (const std::invalid_argument& error)
    {
        return {false, record, error.what(), {}};
    }

    transaction.finish();
    return {true, 0, "", taskIds};
}

} // namespace storage
