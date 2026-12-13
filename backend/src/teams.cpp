#include <stdexcept>
#include "database.h"
#include "auth_internal.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"
#include "validation.h"
#include <limits>

using namespace std;

namespace auth_internal {
#ifndef TASKMANAGER_POSTGRES
struct Team {
    int id;
    string name;
    string code;
};
static map<int, Team> teams;
static int nextTeamId = 1;
#endif

bool teamExists(int id) {
#ifdef TASKMANAGER_POSTGRES
    return storage::findTeamById(database::connection(), id).has_value();
#else
    return teams.count(id) != 0;
#endif
}

// Команды и личные области используют разные ключи: -teamId и +userId.
static string teamJson(const User& user) {
    if (!user.teamId) {
        return "{\"team\":null}";
    }
#ifdef TASKMANAGER_POSTGRES
    auto stored = storage::findTeamById(database::connection(), user.teamId);
    if (!stored) throw std::runtime_error("Team not found");
    const auto& team = *stored;
#else
    const Team& team = teams.at(user.teamId);
#endif
    string result = "{\"team\":{\"id\":" + to_string(team.id) + ",\"name\":\"" +
                    escapeJson(team.name) + "\",\"code\":\"" + team.code + "\",\"members\":[";
    bool first = true;
#ifdef TASKMANAGER_POSTGRES
    for (const auto& member : storage::listTeamMembers(database::connection(), team.id)) {
        if (!first) result += ',';
        first = false;
        result += userJson(member.id, member.username);
    }
#else
    for (const auto& entry : users) {
        if (entry.second.teamId == team.id) {
            if (!first) {
                result += ',';
            }
            first = false;
            result += userJson(entry.second.id, entry.second.name);
        }
    }
    #endif
    return result + "]}}";
}
static HttpResponse leaveTeam(User& user, const map<string, string>& params) {
    if (!params.count("teamId") || !isValidId(params.at("teamId"))) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (!user.teamId || user.teamId != stoi(params.at("teamId"))) {
        return makeErrorResponse(409, "Team changed");
    }
    int id = user.teamId;
#ifdef TASKMANAGER_POSTGRES
    if (storage::leaveTeam(database::connection(), user.id, id) != storage::LeaveResult::Left) return makeErrorResponse(409, "Team changed");
#else
    bool last = true;
    for (const auto& entry : users) {
        if (entry.second.id != user.id && entry.second.teamId == id) {
            last = false;
            break;
        }
    }
    if (!last) {
        WorkspaceGuard scope(-id);
        for (int i = 0; i < taskCount; ++i) {
            if (tasks[i].ownerId == user.id) {
                tasks[i].ownerId.reset();
            }
        }
    } else {
        // Последний участник удаляет пустую команду вместе с её областью.
        discardTaskWorkspace(-id);
        discardTagWorkspace(-id);
        discardGraphWorkspace(-id);
        teams.erase(id);
    }
    #endif
    user.teamId = 0;
    return json(teamJson(user));
}

static HttpResponse createTeam(User& user, const map<string, string>& params) {
    if (!params.count("name") || !isValidTitle(params.at("name"))) {
        return makeErrorResponse(400, "Invalid team name");
    }
#ifdef TASKMANAGER_POSTGRES
    auto& db = database::connection();
    Bytes random{};
    for (int i = 0; i < 10; ++i) {
        if (!randomBytes(random)) return makeErrorResponse(500, "Random generator failed");
        string code = tokenString(random).substr(0, 24);
        auto id = storage::createTeam(db, params.at("name"), code);
        if (!id) continue;
        auto joined = storage::joinTeam(db, user.id, code);
        if (joined.result != storage::JoinResult::Joined) return makeErrorResponse(409, "Team changed");
        user.teamId = *id;
        return json(teamJson(user), 201);
    }
    return makeErrorResponse(500, "Cannot generate team code");
#else
    if (nextTeamId == std::numeric_limits<int>::max()) {
        return makeErrorResponse(409, "Team limit reached");
    }
    Bytes random{};
    string code;
    bool duplicate;
    do {
        if (!randomBytes(random)) {
            return makeErrorResponse(500, "Random generator failed");
        }
        code = tokenString(random).substr(0, 24);
        duplicate = false;
        for (const auto& entry : teams) {
            if (entry.second.code == code) {
                duplicate = true;
                break;
            }
        }
    } while (duplicate);
    Team team{nextTeamId, params.at("name"), code};
    teams.emplace(team.id, team);
    user.teamId = nextTeamId++;
    return json(teamJson(user), 201);
#endif
}

static HttpResponse joinTeam(User& user, const map<string, string>& params) {
    if (!params.count("code")) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    string code = lowerName(params.at("code"));
    if (code.size() != 24 || code.find_first_not_of("0123456789abcdef") != string::npos) {
        return makeErrorResponse(400, "Invalid team code");
    }
#ifdef TASKMANAGER_POSTGRES
    auto result = storage::joinTeam(database::connection(), user.id, code);
    if (result.result == storage::JoinResult::Joined && result.team) {
        user.teamId = result.team->id;
        return json(teamJson(user));
    }
    if (result.result == storage::JoinResult::AlreadyInTeam) return makeErrorResponse(409, "Already in a team");
#else
    for (const auto& entry : teams) {
        if (entry.second.code == code) {
            user.teamId = entry.first;
            return json(teamJson(user));
        }
    }
    #endif
    return makeErrorResponse(404, "Team not found");
}

HttpResponse teamRoute(User& user, const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.path == "/api/team" && req.method == "GET") {
        return json(teamJson(user));
    }
    if (req.path != "/api/team" && req.path != "/api/team/join" && req.path != "/api/team/leave") {
        return makeErrorResponse(404, "Not found");
    }
    if (req.method != "POST") {
        return makeErrorResponse(405, "Method not allowed");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> params;
    if (!parseParams(req.body, params) || params.size() != 1) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.path == "/api/team/leave") {
        return leaveTeam(user, params);
    }
    if (user.teamId) {
        return makeErrorResponse(409, "Already in a team");
    }
    if (req.path == "/api/team") {
        return createTeam(user, params);
    }
    return joinTeam(user, params);
}

HttpResponse assignTask(const User& user, const HttpRequest& req) {
    if (req.method != "POST") {
        return makeErrorResponse(405, "Method not allowed");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    map<string, string> params;
    if (!parseParams(req.body, params) || params.size() != 2 || !params.count("taskId") ||
        !params.count("userId") || !isValidId(params.at("taskId"))) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    const string& target = params.at("userId");
    if (target != "0" && !isValidId(target)) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    Task* task = findTaskById(stoi(params.at("taskId")));
    if (!task) {
        return makeErrorResponse(404, "Task not found");
    }
    int id = stoi(target);
    if (id) {
        const User* member = userById(id);
        if (!member || member->teamId != user.teamId) {
            return makeErrorResponse(403, "Not a team member");
        }
    }
#ifdef TASKMANAGER_POSTGRES
    auto assigned = storage::assignTeamTask(database::connection(), task->id, user.teamId, id);
    if (assigned.result != storage::AssignResult::Updated) return makeErrorResponse(403, "Assignment rejected");
#endif
    if (id == 0) {
        task->ownerId.reset();
    } else {
        task->ownerId = id;
    }
    return json(getTaskJson(*task));
}
} // namespace auth_internal
