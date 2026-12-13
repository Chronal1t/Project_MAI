#include "database.h"
#include "auth.h"
#include "routes.h"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <string>

using namespace std;
struct Client {
    string cookie;
    int id = 0;
    int team = 0;
};
static Router router;
static int passed = 0;
static void check(bool result, const string& name) {
    if (!result) throw runtime_error(name);
    ++passed;
    cout << "[OK] " << name << '\n';
}
static int number(const string& body, const string& key) {
    string prefix = "\"" + key + "\":";
    auto pos = body.find(prefix);
    if (pos == string::npos) throw runtime_error("Missing field: " + key);
    return stoi(body.substr(pos + prefix.size()));
}
static string text(const string& body, const string& key) {
    string prefix = "\"" + key + "\":\"";
    auto pos = body.find(prefix);
    if (pos == string::npos) throw runtime_error("Missing field: " + key);
    pos += prefix.size();
    return body.substr(pos, body.find('"', pos) - pos);
}
static HttpResponse request(Client& client, const string& method, const string& path,
                            const string& body = "", const string& type = "application/x-www-form-urlencoded") {
    HttpRequest req;
    req.method = method;
    auto pos = path.find('?');
    req.path = path.substr(0, pos);
    if (pos != string::npos) req.query = path.substr(pos + 1);
    req.body = body;
    req.headers["host"] = "localhost:8080";
    req.headers["content-type"] = type;
    if (!client.cookie.empty()) req.headers["cookie"] = client.cookie;
    if (client.id) req.headers["x-workspace-user"] = to_string(client.id);
    if (client.team) req.headers["x-workspace-team"] = to_string(client.team);
    HttpResponse res = dispatchAuthenticated(router, req);
    auto cookie = res.headers.find("Set-Cookie");
    if (cookie != res.headers.end()) client.cookie = cookie->second.substr(0, cookie->second.find(';'));
    return res;
}
static HttpResponse expect(Client& client, const string& method, const string& path, int status,
                           const string& body = "", const string& type = "application/x-www-form-urlencoded") {
    HttpResponse res = request(client, method, path, body, type);
    check(res.statusCode == status, method + " " + path + " -> " + to_string(status) +
          " (actual " + to_string(res.statusCode) + ")");
    return res;
}
static void registerUser(Client& client, const string& username) {
    auto res = expect(client, "POST", "/api/auth/register", 201, "username=" + username + "&password=TestPassword123!");
    client.id = number(res.body, "id");
}
static int create(Client& client, const string& name) {
    return number(expect(client, "POST", "/api/tasks", 201, "name=" + name + "&priority=1").body, "id");
}
static string taskPath(int id) { return "/api/tasks/" + to_string(id); }
int main(int argc, char* argv[]) {
    try {
        const char* db = getenv("PGDATABASE");
        if (!db || string(db).find("taskmanager_test_") != 0) throw runtime_error("Use a disposable taskmanager_test_ database");
        database::checkDatabase();
        registerRoutes(router);
        if (argc == 2 && string(argv[1]) == "--verify") {
            Client saved;
            auto login = expect(saved, "POST", "/api/auth/login", 200, "username=alice_test&password=TestPassword123!");
            saved.id = number(login.body, "id");
            auto personal = expect(saved, "GET", "/api/tasks?q=changed", 200);
            check(personal.body.find("Changed") != string::npos, "Personal task after process restart");
            auto team = expect(saved, "GET", "/api/team", 200);
            saved.team = number(team.body, "id");
            check(team.body.find("PersistentTeam") != string::npos, "Team membership after restart");
            auto data = expect(saved, "GET", "/api/tasks/export?format=json", 200);
            check(data.body.find("PersistentTag") != string::npos && data.body.find("PersistentA") != string::npos &&
                  data.body.find("PersistentB") != string::npos && data.body.find("\"dependsOn\":[") != string::npos,
                  "Tasks, tags and dependencies after restart");
            cout << "Restart verification: " << passed << " checks passed\n";
            return 0;
        }
        Client a, b, outsider;
        registerUser(a, "alice_test"); registerUser(b, "bob_test"); registerUser(outsider, "other_test");
        int personal = create(a, "Private");
        int other = create(b, "Other");
        check(personal != other, "Globally unique task IDs");
        expect(b, "GET", taskPath(personal), 404);
        expect(a, "PUT", taskPath(personal), 200, "name=Changed&priority=2&deadline=2028-02-29");
        expect(a, "GET", "/api/tasks?q=changed&searchMode=binary&priority=2", 200);
        auto team = expect(a, "POST", "/api/team", 201, "name=TestTeam");
        int teamId = number(team.body, "id");
        string code = text(team.body, "code");
        expect(b, "POST", "/api/team/join", 200, "code=" + code);
        a.team = b.team = outsider.team = teamId;
        expect(outsider, "GET", "/api/tasks", 403);
        int first = create(a, "First"), second = create(b, "Second");
        string dependency = "taskId=" + to_string(second) + "&dependsOnId=" + to_string(first);
        expect(a, "POST", "/api/dependencies", 201, dependency);
        expect(b, "POST", "/api/dependencies", 409, "taskId=" + to_string(first) + "&dependsOnId=" + to_string(second));
        expect(b, "PATCH", taskPath(second) + "/status", 409, "status=true");
        expect(a, "PATCH", taskPath(first) + "/status", 200, "status=true");
        expect(b, "PATCH", taskPath(second) + "/status", 200, "status=true");
        expect(a, "PATCH", taskPath(first) + "/status", 409, "status=false");
        int tag = number(expect(a, "POST", "/api/tags", 201, "name=TestTag").body, "id");
        expect(b, "POST", "/api/tags", 409, "name=testtag");
        expect(a, "POST", "/api/task-tags", 201, "taskId=" + to_string(first) + "&tagId=" + to_string(tag));
        expect(b, "POST", "/api/team/assign", 200, "taskId=" + to_string(first) + "&userId=" + to_string(b.id));
        expect(a, "GET", "/api/tasks?assignee=" + to_string(b.id), 200);
        expect(a, "GET", "/api/graph", 200);
        expect(a, "GET", "/api/tasks/recommendations", 200);
        auto exported = expect(b, "GET", "/api/tasks/export?format=json", 200);
        check(exported.body.find("TestTag") != string::npos, "Export includes persisted tags");
        int before = number(expect(a, "GET", "/api/tasks/stats", 200).body, "total");
        string valid = R"([{"id":1,"name":"Imported A","priority":1,"status":true,"tags":["ImportTag"]},{"id":2,"name":"Imported B","priority":2,"dependsOn":[1]}])";
        expect(a, "POST", "/api/tasks/import", 201, valid, "application/json");
        string cycle = R"([{"id":1,"name":"Bad A","priority":1,"dependsOn":[2]},{"id":2,"name":"Bad B","priority":2,"dependsOn":[1]}])";
        expect(a, "POST", "/api/tasks/import", 409, cycle, "application/json");
        check(number(expect(b, "GET", "/api/tasks/stats", 200).body, "total") == before + 2, "Atomic import and rollback");
        // Несколько потоков создают задачи в одной области. Каждый запрос открывает новое соединение.
        atomic<int> successful{0};
        thread threads[4];
        for (int i = 0; i < 4; ++i) {
            threads[i] = thread([&, i] {
                Client c = a;
                for (int j = 0; j < 5; ++j) {
                    auto res = request(c, "POST", "/api/tasks", "name=Concurrent" + to_string(i * 5 + j) + "&priority=3");
                    if (res.statusCode == 201) ++successful;
                }
            });
        }
        for (auto& worker : threads) worker.join();
        check(successful == 20, "20 parallel writes");
        check(number(expect(b, "GET", "/api/tasks/stats", 200).body, "total") == before + 22, "No lost writes");
        expect(b, "POST", "/api/team/leave", 200, "teamId=" + to_string(teamId));
        expect(b, "GET", "/api/tasks", 403);
        auto unassigned = expect(a, "GET", taskPath(first), 200);
        check(unassigned.body.find("\"ownerId\":null") != string::npos, "Leave removes assignment");
        expect(a, "DELETE", taskPath(first), 200);
        auto links = expect(a, "GET", "/api/dependencies", 200);
        check(links.body.find("\"dependsOnId\":" + to_string(first) + "}") == string::npos, "Delete removes dependencies");
        expect(a, "POST", "/api/team/leave", 200, "teamId=" + to_string(teamId));
        a.team = b.team = 0;
        auto saved = expect(a, "GET", taskPath(personal), 200);
        check(saved.body.find("Changed") != string::npos, "Personal data survives team deletion and reconnects");
        expect(a, "POST", "/api/auth/logout", 200);
        expect(a, "GET", "/api/tasks", 401);
        expect(a, "POST", "/api/auth/login", 200, "username=alice_test&password=TestPassword123!");
        expect(a, "GET", taskPath(personal), 200);
        auto persistentTeam = expect(a, "POST", "/api/team", 201, "name=PersistentTeam");
        a.team = number(persistentTeam.body, "id");
        string persistent = R"([{"id":1,"name":"PersistentA","priority":1,"tags":["PersistentTag"]},{"id":2,"name":"PersistentB","priority":2,"dependsOn":[1]}])";
        expect(a, "POST", "/api/tasks/import", 201, persistent, "application/json");
        cout << "Database integration: " << passed << " checks passed\n";
        return 0;
    } catch (const exception& error) {
        cerr << "[FAIL] " << error.what() << '\n';
        return 1;
    }
}
