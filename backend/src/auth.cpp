#include "database.h"
#include "auth.h"
#include "auth_internal.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"
#include "validation.h"
#include <stdexcept>
#include <iostream>

using namespace std;

namespace auth_internal {
map<string, User> users;
std::mutex sessionMutex;

User* userById(int id) {
#ifdef TASKMANAGER_POSTGRES
    auto stored = storage::findUserById(database::connection(), id);
    if (!stored) return nullptr;
    thread_local User found{};
    found = User{}; found.id = stored->id; found.name = stored->username; found.teamId = stored->teamId;
    return &found;
#else
    for (auto& pair : users) {
        if (pair.second.id == id) {
            return &pair.second;
        }
    }
    return nullptr;
#endif
}
HttpResponse json(const string& body, int status) {
    HttpResponse res;
    res.statusCode = status;
    res.contentType = "application/json";
    res.body = body;
    return res;
}
string userJson(int id, const string& name) {
    return "{\"id\":" + to_string(id) + ",\"username\":\"" + escapeJson(name) + "\"}";
}

WorkspaceGuard::WorkspaceGuard(int owner) : id(owner) {
    try {
        swapTaskWorkspace(id);
        task = true;
        swapTagWorkspace(id);
        tag = true;
        swapGraphWorkspace(id);
        graph = true;
    } catch (...) {
        restore();
        throw;
    }
}

void WorkspaceGuard::restore() {
    if (graph) {
        swapGraphWorkspace(id);
    }
    if (tag) {
        swapTagWorkspace(id);
    }
    if (task) {
        swapTaskWorkspace(id);
    }
}

WorkspaceGuard::~WorkspaceGuard() {
    restore();
#ifdef TASKMANAGER_POSTGRES
    discardTaskWorkspace(id); discardTagWorkspace(id); discardGraphWorkspace(id);
#endif
}
} // namespace auth_internal

namespace {
using namespace auth_internal;

// Доступ разрешён только с локального сайта приложения.
bool allowedOrigin(const HttpRequest& req) {
    string host = req.getHeader("Host");
    string origin = req.getHeader("Origin");
    if (!host.empty() && host != "localhost:8080" && host != "127.0.0.1:8080") {
        return false;
    }
    if (!origin.empty() && (host.empty() || origin != "http://" + host)) {
        return false;
    }
    return req.getHeader("Sec-Fetch-Site") != "cross-site";
}

// Проверяем выбранную область до вызова обычного обработчика задач.
HttpResponse dispatchWorkspace(const Router& router, const HttpRequest& req, User& user) {
    string requested = req.getHeader("X-Workspace-Team");
    int teamId = 0;
    if (!requested.empty()) {
        if (!isValidId(requested)) {
            return makeErrorResponse(400, "Invalid team ID");
        }
        teamId = stoi(requested);
        if (teamId != user.teamId || !teamExists(teamId)) {
            return makeErrorResponse(403, "Team access denied");
        }
    }
    if (req.path == "/api/team/assign" && teamId == 0) {
        return makeErrorResponse(403, "Team access denied");
    }
    int workspaceId = user.id;
    if (teamId != 0) {
        workspaceId = -teamId;
    }
    WorkspaceGuard scope(workspaceId);
#ifdef TASKMANAGER_POSTGRES
    database::loadWorkspace();
#endif
    if (req.path == "/api/team/assign") {
        return assignTask(user, req);
    }
    return router.dispatch(req);
}

HttpResponse dispatchApi(const Router& router, const HttpRequest& req) {
    User authenticated{};
    {
        std::lock_guard<std::mutex> lock(sessionMutex);
        purgeExpired();
        if (req.path.compare(0, 10, "/api/auth/") == 0) return authRoute(req);
        User* user = sessionUser(req);
        if (!user) return makeErrorResponse(401, "Authentication required");
        authenticated = *user;
    }
    User* user = &authenticated;
#ifndef TASKMANAGER_POSTGRES
    // В модульных тестах без БД изменения членства остаются в исходном объекте.
    user = userById(authenticated.id);
#endif
    string expected = req.getHeader("X-Workspace-User");
    if (!expected.empty() && expected != to_string(user->id)) {
        return makeErrorResponse(409, "Account changed");
    }
    if (req.path == "/api/team" || req.path == "/api/team/join" || req.path == "/api/team/leave") {
        return teamRoute(*user, req);
    }
    return dispatchWorkspace(router, req, *user);
}
} // namespace

HttpResponse dispatchAuthenticated(const Router& router, const HttpRequest& req) {
    if (!allowedOrigin(req)) {
        return makeErrorResponse(403, "Origin not allowed");
    }
    if (req.path.compare(0, 5, "/api/") != 0) {
        return router.dispatch(req);
    }
    HttpResponse res;
    try {
#ifdef TASKMANAGER_POSTGRES
        database::Request transaction(req.method == "GET");
        res = dispatchApi(router, req);
        if (res.statusCode >= 200 && res.statusCode < 300) transaction.commit();
#else
        res = dispatchApi(router, req);
#endif
    } catch (const std::exception& error) {
        std::cerr << "API error: " << error.what() << std::endl;
        res = makeErrorResponse(500, "Internal server error");
    }
    res.headers["Cache-Control"] = "no-store";
    res.headers["X-Content-Type-Options"] = "nosniff";
    return res;
}
