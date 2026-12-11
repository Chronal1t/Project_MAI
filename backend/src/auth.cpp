#include "auth.h"
#include "auth_internal.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"
#include "validation.h"
#include <stdexcept>

using namespace std;

namespace auth_internal {
map<string, User> users;

User* userById(int id) {
    for (auto& pair : users) {
        if (pair.second.id == id) {
            return &pair.second;
        }
    }
    return nullptr;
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
HttpResponse dispatchWorkspace(Router& router, const HttpRequest& req, User& user) {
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
    if (req.path == "/api/team/assign") {
        return assignTask(user, req);
    }
    return router.dispatch(req);
}

HttpResponse dispatchApi(Router& router, const HttpRequest& req) {
    purgeExpired();
    if (req.path.compare(0, 10, "/api/auth/") == 0) {
        return authRoute(req);
    }
    User* user = sessionUser(req);
    if (user == nullptr) {
        return makeErrorResponse(401, "Authentication required");
    }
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

HttpResponse dispatchAuthenticated(Router& router, const HttpRequest& req) {
    if (!allowedOrigin(req)) {
        return makeErrorResponse(403, "Origin not allowed");
    }
    if (req.path.compare(0, 5, "/api/") != 0) {
        return router.dispatch(req);
    }
    HttpResponse res;
    try {
        res = dispatchApi(router, req);
    } catch (const std::exception&) {
        res = makeErrorResponse(500, "Internal server error");
    }
    res.headers["Cache-Control"] = "no-store";
    res.headers["X-Content-Type-Options"] = "nosniff";
    return res;
}
