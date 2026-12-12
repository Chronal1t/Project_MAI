#include "tag_repository.h"
#include "storage_internal.h"
#include "../validation.h"

namespace
{

std::string normalizeName(const std::string& name)
{
    if (!isValidTitle(name))
    {
        throw std::invalid_argument("Invalid tag name.");
    }
    size_t first = name.find_first_not_of(' ');
    return name.substr(first, name.find_last_not_of(' ') - first + 1);
}

storage::StoredTag readTag(PGresult* result, int row)
{
    return {std::stoi(PQgetvalue(result, row, 0)), PQgetvalue(result, row, 1)};
}

} // namespace

namespace storage
{

std::optional<int> createTag(PGconn& connection, const TaskScope& scope, const std::string& name)
{
    std::string scopeText = std::to_string(detail::scopeId(scope));
    std::string validName = normalizeName(name);
    const char* parameters[] = {scopeText.c_str(), validName.c_str()};
    const char* sql;
    if (scope.teamId > 0)
    {
        sql = "INSERT INTO public.tags (team_id, name) VALUES ($1, $2) "
              "ON CONFLICT (team_id, (public.tag_name_key(name)) COLLATE \"C\") "
              "WHERE owner_id IS NULL DO NOTHING RETURNING id";
    }
    else
    {
        sql = "INSERT INTO public.tags (owner_id, name) VALUES ($1, $2) "
              "ON CONFLICT (owner_id, (public.tag_name_key(name)) COLLATE \"C\") "
              "WHERE team_id IS NULL DO NOTHING RETURNING id";
    }

    detail::Transaction transaction(connection);
    detail::lockGraph(connection);
    detail::QueryResult result = detail::query(connection, sql, 2, parameters);
    std::optional<int> id;
    if (PQntuples(result.get()) > 0)
    {
        id = std::stoi(PQgetvalue(result.get(), 0, 0));
    }
    transaction.finish();
    return id;
}

std::optional<StoredTag> findTagByName(PGconn& connection, const TaskScope& scope, const std::string& name)
{
    std::string scopeText = std::to_string(detail::scopeId(scope));
    std::string validName = normalizeName(name);
    const char* parameters[] = {scopeText.c_str(), validName.c_str()};
    std::string sql = "SELECT id, name FROM public.tags WHERE " + detail::scopeCondition(scope, "", 1) +
        " AND public.tag_name_key(name) COLLATE \"C\" = public.tag_name_key($2)";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 2, parameters);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt;
    }
    return readTag(result.get(), 0);
}

std::vector<StoredTag> listTags(PGconn& connection, const TaskScope& scope)
{
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {scopeText.c_str()};
    std::string sql = "SELECT id, name FROM public.tags WHERE " + detail::scopeCondition(scope, "", 1) +
        " ORDER BY id";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 1, parameters);
    std::vector<StoredTag> tags;
    for (int i = 0; i < PQntuples(result.get()); ++i)
    {
        tags.push_back(readTag(result.get(), i));
    }
    return tags;
}

bool deleteTag(PGconn& connection, const TaskScope& scope, int tagId)
{
    if (tagId <= 0)
    {
        throw std::invalid_argument("Invalid tag ID.");
    }
    std::string scopeText = std::to_string(detail::scopeId(scope));
    std::string tagText = std::to_string(tagId);
    const char* parameters[] = {scopeText.c_str(), tagText.c_str()};
    std::string sql = "DELETE FROM public.tags WHERE id = $2 AND " + detail::scopeCondition(scope, "", 1) +
        " RETURNING id";

    // При удалении тега его связи удаляет ON DELETE CASCADE
    detail::Transaction transaction(connection);
    detail::lockGraph(connection);
    detail::QueryResult result = detail::query(connection, sql.c_str(), 2, parameters);
    bool deleted = PQntuples(result.get()) > 0;
    transaction.finish();
    return deleted;
}

TagLinkResult addTaskTag(PGconn& connection, const TaskScope& scope, int taskId, int tagId)
{
    if (taskId <= 0 || tagId <= 0)
    {
        throw std::invalid_argument("Invalid task or tag ID.");
    }
    std::string taskText = std::to_string(taskId);
    std::string tagText = std::to_string(tagId);
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {taskText.c_str(), tagText.c_str(), scopeText.c_str()};

    detail::Transaction transaction(connection);
    detail::lockGraph(connection);

    // Проверяем обе записи в одной области и блокируем их до добавления связи
    std::string sql = "SELECT t.id FROM public.tasks t CROSS JOIN public.tags g "
        "WHERE t.id = $1 AND g.id = $2 AND " + detail::scopeCondition(scope, "t", 3) + " AND " +
        detail::scopeCondition(scope, "g", 3) + " FOR UPDATE OF t, g";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 3, parameters);
    if (PQntuples(result.get()) == 0)
    {
        transaction.finish();
        return TagLinkResult::NotFound;
    }

    result = detail::query(connection, "INSERT INTO public.task_tags (task_id, tag_id) VALUES ($1, $2) "
        "ON CONFLICT (task_id, tag_id) DO NOTHING RETURNING task_id", 2, parameters);
    TagLinkResult added = PQntuples(result.get()) > 0 ? TagLinkResult::Added : TagLinkResult::AlreadyExists;
    transaction.finish();
    return added;
}

bool removeTaskTag(PGconn& connection, const TaskScope& scope, int taskId, int tagId)
{
    if (taskId <= 0 || tagId <= 0)
    {
        throw std::invalid_argument("Invalid task or tag ID.");
    }
    std::string taskText = std::to_string(taskId);
    std::string tagText = std::to_string(tagId);
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {taskText.c_str(), tagText.c_str(), scopeText.c_str()};
    std::string sql = "DELETE FROM public.task_tags l USING public.tasks t, public.tags g "
        "WHERE l.task_id = t.id AND l.tag_id = g.id AND t.id = $1 AND g.id = $2 AND " +
        detail::scopeCondition(scope, "t", 3) + " AND " + detail::scopeCondition(scope, "g", 3) +
        " RETURNING l.task_id";

    detail::Transaction transaction(connection);
    detail::lockGraph(connection);
    detail::QueryResult result = detail::query(connection, sql.c_str(), 3, parameters);
    bool removed = PQntuples(result.get()) > 0;
    transaction.finish();
    return removed;
}

std::vector<TaskTagLink> listTaskTags(PGconn& connection, const TaskScope& scope)
{
    std::string scopeText = std::to_string(detail::scopeId(scope));
    const char* parameters[] = {scopeText.c_str()};
    std::string sql = "SELECT l.task_id, l.tag_id FROM public.task_tags l "
        "JOIN public.tasks t ON t.id = l.task_id JOIN public.tags g ON g.id = l.tag_id WHERE " +
        detail::scopeCondition(scope, "t", 1) + " AND " + detail::scopeCondition(scope, "g", 1) +
        " ORDER BY l.task_id, l.tag_id";
    detail::QueryResult result = detail::query(connection, sql.c_str(), 1, parameters);
    std::vector<TaskTagLink> links;
    for (int i = 0; i < PQntuples(result.get()); ++i)
    {
        links.push_back({std::stoi(PQgetvalue(result.get(), i, 0)), std::stoi(PQgetvalue(result.get(), i, 1))});
    }
    return links;
}

} // namespace storage
