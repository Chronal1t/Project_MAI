#include "database.h"
#include "controllers.h"
#include "tasks.h"
#include "validation.h"
#include "algorithms_bridge.h"
#include "graph.h"
#include "tags.h"
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>

using namespace std;

HttpResponse handleGetRoot(const HttpRequest&) {
    HttpResponse res;
    ifstream file("../frontend/index.html", ios::binary);
    if (!file) {
        res.statusCode = 404;
        res.body = "<h1>404 File not found</h1>";
        return res;
    }
    res.body = string(istreambuf_iterator<char>(file), istreambuf_iterator<char>());
    return res;
}

HttpResponse handleGetCss(const HttpRequest&) {
    HttpResponse res;
    res.contentType = "text/css; charset=utf-8";
    ifstream file("../frontend/style.css", ios::binary);
    if (!file) {
        res.statusCode = 404;
        res.body = "/* not found */";
        return res;
    }
    res.body = string(istreambuf_iterator<char>(file), istreambuf_iterator<char>());
    return res;
}

static HttpResponse jsonResponse(const string& body, int code = 200) {
    HttpResponse res;
    res.statusCode = code;
    res.contentType = "application/json";
    res.body = body;
    return res;
}

// Общая проверка формы для создания и редактирования.
static HttpResponse readTaskFields(const HttpRequest& req, Task& task) {
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> params;
    if (!parseParams(req.body, params)) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    for (const auto& entry : params) {
        if (entry.first != "name" && entry.first != "priority" && entry.first != "deadline") {
            return makeErrorResponse(400, "Invalid parameters");
        }
    }
    const string& name = params["name"];
    const string& priority = params["priority"];
    const string& deadline = params["deadline"];
    if (!isValidTitle(name)) {
        return makeErrorResponse(400, "Invalid name");
    }
    if (!isValidPriority(priority)) {
        return makeErrorResponse(400, "Invalid priority");
    }
    if (!isValidDeadline(deadline)) {
        return makeErrorResponse(400, "Invalid deadline");
    }
    task.name = name;
    task.priority = stoi(priority);
    task.deadline = deadline.empty() ? nullopt : optional<string>(deadline);
    return HttpResponse{};
}

// Извлекаем ID из /api/tasks/:id или /api/tasks/:id/status.
static int getPathId(const string& path, const string& suffix = "") {
    const string prefix = "/api/tasks/";
    if (path.compare(0, prefix.size(), prefix) != 0 ||
        path.size() < prefix.size() + suffix.size()) {
        return 0;
    }
    if (!suffix.empty() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return 0;
    }
    string id = path.substr(prefix.size(), path.size() - prefix.size() - suffix.size());
    return isValidId(id) ? stoi(id) : 0;
}

HttpResponse handleGetTasks(const HttpRequest& req) {
    map<string, string> params;
    if (!parseParams(req.query, params)) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    for (const auto& entry : params) {
        const string& key = entry.first;
        if (key != "q" && key != "status" && key != "priority" && key != "deadline" &&
            key != "deadlineFrom" && key != "deadlineTo" && key != "tagId" && key != "assignee" &&
            key != "searchMode" && key != "sort" && key != "algorithm" && key != "direction" &&
            key != "top" && key != "topMethod") {
            return makeErrorResponse(400, "Invalid parameters");
        }
    }
    string q = params["q"];
    size_t first = q.find_first_not_of(' ');
    q = first == string::npos ? "" : q.substr(first, q.find_last_not_of(' ') - first + 1);
    if (!q.empty() && !isValidTitle(q)) {
        return makeErrorResponse(400, "Invalid query");
    }
    const string& statusStr = params["status"];
    const string& priorityStr = params["priority"];
    const string& deadline = params["deadline"];
    const string& deadlineFrom = params["deadlineFrom"];
    const string& deadlineTo = params["deadlineTo"];
    if ((deadline != "none" && !isValidDeadline(deadline)) || !isValidDeadline(deadlineFrom) ||
        !isValidDeadline(deadlineTo)) {
        return makeErrorResponse(400, "Invalid deadline");
    }
    if ((!deadlineFrom.empty() && !deadlineTo.empty() && deadlineFrom > deadlineTo) ||
        (deadline == "none" && (!deadlineFrom.empty() || !deadlineTo.empty()))) {
        return makeErrorResponse(400, "Invalid deadline range");
    }
    if (!priorityStr.empty() && !isValidPriority(priorityStr)) {
        return makeErrorResponse(400, "Invalid priority");
    }
    optional<bool> status;
    if (statusStr == "true") {
        status = true;
    } else if (statusStr == "false") {
        status = false;
    } else if (!statusStr.empty()) {
        return makeErrorResponse(400, "Invalid status");
    }
    int priority = priorityStr.empty() ? 0 : stoi(priorityStr);
    const string& searchMode = params["searchMode"];
    const string& sort = params["sort"];
    const string& algorithm = params["algorithm"];
    const string& direction = params["direction"];
    const string& top = params["top"];
    const string& topMethod = params["topMethod"];
    if ((!searchMode.empty() && searchMode != "linear" && searchMode != "binary") ||
        (!sort.empty() && sort != "name" && sort != "priority" && sort != "deadline") ||
        (!algorithm.empty() && algorithm != "quick" && algorithm != "insertion" &&
         algorithm != "merge") ||
        (!direction.empty() && direction != "asc" && direction != "desc") ||
        (!top.empty() && !isValidId(top)) ||
        (!topMethod.empty() && topMethod != "sort" && topMethod != "bst")) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    const string& tag = params["tagId"];
    int tagIds[1000], tagCount = 0;
    if (!tag.empty()) {
        size_t start = 0;
        while (true) {
            size_t end = tag.find(',', start);
            string value = tag.substr(start, end == string::npos ? end : end - start);
            if (!isValidId(value) || tagCount == 1000) {
                return makeErrorResponse(400, "Invalid ID");
            }
            int id = stoi(value);
            if (!tagExists(id)) {
                return makeErrorResponse(404, "Tag not found");
            }
            tagIds[tagCount++] = id;
            if (end == string::npos) {
                break;
            }
            start = end + 1;
        }
    }
    const string& assignee = params["assignee"];
    if (!assignee.empty() && (!currentTeamId() || (assignee != "none" && !isValidId(assignee)))) {
        return makeErrorResponse(400, "Invalid assignee filter");
    }
    if (!top.empty()) {
        if (status && *status) {
            return jsonResponse("[]");
        }
        status = false;
    }
    std::unique_ptr<Task[]> buffer(new Task[taskCount]);
    Task* results = buffer.get();
    int count = filterTasks(tasks, taskCount, status, priority, results,
                            searchMode == "binary" ? "" : q, deadline, deadlineFrom, deadlineTo);
    if (tagCount) {
        int matched = 0;
        for (int i = 0; i < count; ++i) {
            bool all = true;
            for (int j = 0; j < tagCount; ++j) {
                if (!taskHasTag(results[i].id, tagIds[j])) {
                    all = false;
                    break;
                }
            }
            if (all) {
                results[matched++] = results[i];
            }
        }
        count = matched;
    }
    if (!assignee.empty()) {
        const int owner = assignee == "none" ? 0 : stoi(assignee);
        int matched = 0;
        for (int i = 0; i < count; ++i) {
            if (results[i].ownerId.value_or(0) == owner) {
                results[matched++] = results[i];
            }
        }
        count = matched;
    }
    if (searchMode == "binary" && !q.empty()) {
        count = binaryNameSearch(results, count, q);
    }
    if (!top.empty()) {
        count = topTasks(results, count, stoi(top), topMethod == "bst");
    } else if (!sort.empty()) {
        sortTaskArray(results, count, sort, algorithm, direction != "desc");
    }
    return jsonResponse(getTasksJson(results, count));
}

HttpResponse handleGetTaskStats(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    return jsonResponse(getTaskStatsJson(tasks, taskCount));
}

HttpResponse handlePostTasks(const HttpRequest& req) {
    Task task{};
    HttpResponse validation = readTaskFields(req, task);
    if (validation.statusCode != 200) {
        return validation;
    }
    if (taskCount >= MAX_TASKS || nextId == numeric_limits<int>::max()) {
        return makeErrorResponse(409, "Task limit reached");
    }
    if (!reserveTasks(taskCount + 1)) {
        return makeErrorResponse(409, "Task limit reached");
    }
    task.id = nextId++;
    task.teamId = currentTeamId();
    task.ownerId = task.teamId ? nullopt : optional<int>(currentOwnerId());
    task.status = false;
#ifdef TASKMANAGER_POSTGRES
    auto area = database::scope();
    task.id = storage::createTask(database::connection(), {area.ownerId, area.teamId, task.name, task.priority, task.deadline.value_or("")});
#endif
    tasks[taskCount++] = task;
    return jsonResponse(getTaskJson(task), 201);
}

HttpResponse handleGetTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) {
        return makeErrorResponse(400, "Invalid ID");
    }
    Task* task = findTaskById(id);
    if (!task) {
        return makeErrorResponse(404, "Task not found");
    }
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handlePutTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) {
        return makeErrorResponse(400, "Invalid ID");
    }
    Task* task = findTaskById(id);
    if (!task) {
        return makeErrorResponse(404, "Task not found");
    }
    // Проверяем все поля до изменения исходной задачи.
    Task updated = *task;
    HttpResponse validation = readTaskFields(req, updated);
    if (validation.statusCode != 200) {
        return validation;
    }
#ifdef TASKMANAGER_POSTGRES
    auto area = database::scope();
    auto& db = database::connection();
    auto row = area.teamId ? storage::updateTeamTask(db, id, area.teamId, updated.name, updated.priority, updated.deadline.value_or(""))
                           : storage::updatePersonalTask(db, id, area.ownerId, updated.name, updated.priority, updated.deadline.value_or(""));
    if (!row) return makeErrorResponse(404, "Task not found");
    updated = database::toTask(*row);
#endif
    *task = updated;
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handlePatchTaskStatus(const HttpRequest& req) {
    int id = getPathId(req.path, "/status");
    if (id == 0) {
        return makeErrorResponse(400, "Invalid ID");
    }
    Task* task = findTaskById(id);
    if (!task) {
        return makeErrorResponse(404, "Task not found");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> params;
    if (!parseParams(req.body, params)) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (params.size() != 1 || params.count("status") != 1) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    const string& status = params.at("status");
    if (status != "true" && status != "false") {
        return makeErrorResponse(400, "Invalid status");
    }
    bool done = status == "true";
    if (task->status != done) {
        if (done && !canCompleteTask(id)) {
            return makeErrorResponse(409, "Task blocked");
        }
        if (!done && !canReopenTask(id)) {
            return makeErrorResponse(409, "Completed dependent task");
        }
#ifdef TASKMANAGER_POSTGRES
        auto area = database::scope();
        auto& db = database::connection();
        auto result = area.teamId ? storage::setTeamTaskStatus(db, id, area.teamId, done)
                                  : storage::setPersonalTaskStatus(db, id, area.ownerId, done);
        if (!result.task) return makeErrorResponse(409, "Task status rejected");
#endif
        task->status = done;
    }
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handleDeleteTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) {
        return makeErrorResponse(400, "Invalid ID");
    }
    if (!deleteTaskById(id)) {
        return makeErrorResponse(404, "Task not found");
    }
#ifdef TASKMANAGER_POSTGRES
    auto area = database::scope();
    auto& db = database::connection();
    auto result = area.teamId ? storage::deleteTeamTask(db, id, area.teamId) : storage::deletePersonalTask(db, id, area.ownerId);
    if (result != storage::DeleteResult::Deleted) return makeErrorResponse(409, "Task deletion rejected");
#endif
    removeTaskDependencies(id);
    removeTaskTags(id);
    return jsonResponse("{\"status\":\"ok\"}");
}
