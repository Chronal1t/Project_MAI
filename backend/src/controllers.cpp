#include "controllers.h"
#include "tasks.h"
#include "validation.h"
#include <fstream>
#include <iterator>
#include <limits>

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

static bool isFormRequest(const HttpRequest& req) {
    string type = req.getHeader("Content-Type");
    type = type.substr(0, type.find(';'));
    size_t first = type.find_first_not_of(" \t");
    if (first == string::npos) return false;
    type = type.substr(first, type.find_last_not_of(" \t") - first + 1);
    for (char& c : type) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return type == "application/x-www-form-urlencoded";
}

// Общая проверка формы для создания и редактирования.
static HttpResponse readTaskFields(const HttpRequest& req, Task& task) {
    if (!isFormRequest(req)) return makeErrorResponse(415, "Unsupported media type");
    map<string, string> params;
    if (!parseParams(req.body, params)) return makeErrorResponse(400, "Invalid parameters");
    for (const auto& entry : params) {
        if (entry.first != "name" && entry.first != "priority" && entry.first != "deadline") {
            return makeErrorResponse(400, "Invalid parameters");
        }
    }
    const string& name = params["name"];
    const string& priority = params["priority"];
    const string& deadline = params["deadline"];
    if (!isValidTitle(name)) return makeErrorResponse(400, "Invalid name");
    if (!isValidPriority(priority)) return makeErrorResponse(400, "Invalid priority");
    if (!isValidDeadline(deadline)) return makeErrorResponse(400, "Invalid deadline");
    task.name = name;
    task.priority = stoi(priority);
    task.deadline = deadline.empty() ? nullopt : optional<string>(deadline);
    return HttpResponse{};
}

// Извлекаем ID из /api/tasks/:id или /api/tasks/:id/status.
static int getPathId(const string& path, const string& suffix = "") {
    const string prefix = "/api/tasks/";
    if (path.compare(0, prefix.size(), prefix) != 0 ||
        path.size() < prefix.size() + suffix.size()) return 0;
    if (!suffix.empty() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0) return 0;
    string id = path.substr(prefix.size(), path.size() - prefix.size() - suffix.size());
    return isValidId(id) ? stoi(id) : 0;
}

HttpResponse handleGetTasks(const HttpRequest& req) {
    map<string, string> params;
    if (!parseParams(req.query, params)) return makeErrorResponse(400, "Invalid parameters");
    const string& q = params["q"];
    const string& statusStr = params["status"];
    const string& priorityStr = params["priority"];
    if (!priorityStr.empty() && !isValidPriority(priorityStr)) return makeErrorResponse(400, "Invalid priority");
    optional<bool> status;
    if (statusStr == "true") status = true;
    else if (statusStr == "false") status = false;
    else if (!statusStr.empty()) return makeErrorResponse(400, "Invalid status");
    int priority = priorityStr.empty() ? 0 : stoi(priorityStr);
    if (q.empty() && !status.has_value() && priority == 0) return jsonResponse(getTasksJson(tasks, taskCount));
    Task results[MAX_TASKS];
    int count = filterTasks(tasks, taskCount, status, priority, results, q);
    return jsonResponse(getTasksJson(results, count));
}

HttpResponse handlePostTasks(const HttpRequest& req) {
    Task task{};
    HttpResponse validation = readTaskFields(req, task);
    if (validation.statusCode != 200) return validation;
    if (taskCount >= MAX_TASKS || nextId == numeric_limits<int>::max()) {
        return makeErrorResponse(409, "Task limit reached");
    }
    task.id = nextId++;
    // Временный локальный пользователь; после авторизации ID берётся из сессии.
    task.ownerId = 1;
    task.teamId = nullopt;
    task.status = false;
    tasks[taskCount++] = task;
    return jsonResponse(getTaskJson(task), 201);
}

HttpResponse handleGetTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) return makeErrorResponse(400, "Invalid ID");
    Task* task = findTaskById(id);
    if (!task) return makeErrorResponse(404, "Task not found");
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handlePutTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) return makeErrorResponse(400, "Invalid ID");
    Task* task = findTaskById(id);
    if (!task) return makeErrorResponse(404, "Task not found");
    // Проверяем все поля до изменения исходной задачи.
    Task updated = *task;
    HttpResponse validation = readTaskFields(req, updated);
    if (validation.statusCode != 200) return validation;
    *task = updated;
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handlePatchTaskStatus(const HttpRequest& req) {
    int id = getPathId(req.path, "/status");
    if (id == 0) return makeErrorResponse(400, "Invalid ID");
    Task* task = findTaskById(id);
    if (!task) return makeErrorResponse(404, "Task not found");
    if (!isFormRequest(req)) return makeErrorResponse(415, "Unsupported media type");
    map<string, string> params;
    if (!parseParams(req.body, params)) return makeErrorResponse(400, "Invalid parameters");
    if (params.size() != 1 || params.count("status") != 1) return makeErrorResponse(400, "Invalid parameters");
    const string& status = params.at("status");
    if (status != "true" && status != "false") return makeErrorResponse(400, "Invalid status");
    task->status = status == "true";
    return jsonResponse(getTaskJson(*task));
}

HttpResponse handleDeleteTask(const HttpRequest& req) {
    int id = getPathId(req.path);
    if (id == 0) return makeErrorResponse(400, "Invalid ID");
    if (!deleteTaskById(id)) return makeErrorResponse(404, "Task not found");
    return jsonResponse("{\"status\":\"ok\"}");
}
