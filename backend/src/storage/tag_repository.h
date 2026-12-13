#pragma once

#include "postgres_connection.h"
#include "storage_scope.h"
#include <optional>
#include <string>
#include "array_list.h"

namespace storage
{

struct StoredTag
{
    int id;
    std::string name;
};

struct TaskTagLink
{
    int taskId;
    int tagId;
};

enum class TagLinkResult
{
    Added,
    AlreadyExists,
    NotFound
};

// Занятое имя даёт std::nullopt
std::optional<int> createTag(PGconn& connection, const TaskScope& scope, const std::string& name);
std::optional<StoredTag> findTagByName(PGconn& connection, const TaskScope& scope, const std::string& name);
ArrayList<StoredTag> listTags(PGconn& connection, const TaskScope& scope);
bool deleteTag(PGconn& connection, const TaskScope& scope, int tagId);

TagLinkResult addTaskTag(PGconn& connection, const TaskScope& scope, int taskId, int tagId);
bool removeTaskTag(PGconn& connection, const TaskScope& scope, int taskId, int tagId);
ArrayList<TaskTagLink> listTaskTags(PGconn& connection, const TaskScope& scope);

} // namespace storage
