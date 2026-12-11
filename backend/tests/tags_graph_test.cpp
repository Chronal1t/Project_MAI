#include "controllers.h"
#include "importer.h"
#include "graph.h"
#include "tags.h"
#include "tasks.h"
#include "router.h"
#include <iostream>

using namespace std;

int total = 0, passed = 0;
void check(const char* label, bool ok) {
    ++total;
    if (ok) ++passed;
    cout << (ok ? "[OK] " : "[FAIL] ") << label << '\n';
}

int main() {
    Router r;
    for (string method : {"GET", "POST", "DELETE"}) {
        r.add(method, "/api/tags", handleTags);
        r.add(method, "/api/task-tags", handleTaskTags);
        r.add(method, "/api/dependencies", handleDependencies);
    }
    r.add("GET", "/api/graph", handleGraph);
    r.add("POST", "/api/tasks/import", handleImportTasks);
    r.add("GET", "/api/tasks", handleGetTasks);
    r.add("GET", "/api/tasks/recommendations", handleRecommendations);
    r.addPrefix("PATCH", "/api/tasks/", handlePatchTaskStatus);
    r.addPrefix("DELETE", "/api/tasks/", handleDeleteTask);
    auto req = [&](string method, string path, string body = "", string query = "", string type = "application/x-www-form-urlencoded") {
        HttpRequest request;
        request.method = method; request.path = path; request.body = body; request.query = query;
        request.headers["content-type"] = type;
        return r.dispatch(request);
    };
    auto tag = [&](string name) { return req("POST", "/api/tags", "name=" + name); };
    auto link = [&](string method, int taskId, int tagId) {
        return req(method, "/api/task-tags", "taskId=" + to_string(taskId) + "&tagId=" + to_string(tagId));
    };
    auto dep = [&](int a, int b) {
        return req("POST", "/api/dependencies", "taskId=" + to_string(a) + "&dependsOnId=" + to_string(b));
    };
    auto list = [&]() { return req("GET", "/api/task-tags").body; };
    auto get = [&](string q) { return req("GET", "/api/tasks", "", q); };
    auto graph = [&]() { return req("GET", "/api/graph").body; };
    auto node = [&](int id, int level, string state, string blockers, string parent) {
        return "{\"task\":" + getTaskJson(*findTaskById(id)) + ",\"level\":" + to_string(level) +
               ",\"state\":\"" + state + "\",\"blockers\":" + blockers + ",\"parentId\":" + parent + "}";
    };
    check("Empty graph", graph() == "{\"nodes\":[],\"edges\":[],\"order\":[]}");
    tasks[0] = {1,1,nullopt,"Alpha",5,false,nullopt};
    tasks[1] = {2,1,nullopt,"Beta",1,false,string("2026-12-20")};
    tasks[2] = {3,1,nullopt,"Gamma",1,false,nullopt};
    tasks[3] = {4,1,nullopt,"Delta",2,false,nullopt};
    taskCount = 4; nextId = 5;
    check("Tags empty", req("GET", "/api/tags").body == "[]");
    check("Create tag", tag(u8"Учёба").statusCode == 201);
    check("Case duplicate", tag(u8"УЧЁБА").statusCode == 409);
    check("Trim duplicate", tag(u8"+Учёба+").statusCode == 409);
    check("Escaped tag", tag("a%22b").body == "{\"id\":2,\"name\":\"a\\\"b\"}");
    check("Blank tag", tag("+++").statusCode == 400);
    check("Invalid encoding", tag("%FF").statusCode == 400);
    check("Long tag", tag(string(201,'a')).statusCode == 400);
    check("Duplicate parameter", req("POST", "/api/tags", "name=a&name=b").statusCode == 400);
    check("Tag unsupported media", req("POST", "/api/tags", "name=x", "", "application/json").statusCode == 415);
    check("Link create", link("POST",1,1).statusCode == 201);
    check("Multiple tags", link("POST",1,2).statusCode == 201);
    check("Shared tag", link("POST",2,1).statusCode == 201);
    check("Duplicate link", link("POST",1,1).statusCode == 409);
    check("Missing task", link("POST",99,1).statusCode == 404);
    check("Missing tag", link("POST",1,99).statusCode == 404);
    check("Filter all tags", get("tagId=1,2").body == "["+getTaskJson(tasks[0])+"]");
    check("Filter tag", get("tagId=2").body == "["+getTaskJson(tasks[0])+"]");
    check("Combined tag filter", get("tagId=1&priority=1&deadlineFrom=2026-12-01").body == "["+getTaskJson(tasks[1])+"]");
    check("Tag plus binary search", get("tagId=1&q=beta&searchMode=binary").body == "["+getTaskJson(tasks[1])+"]");
    check("Tag before top N", get("tagId=2&top=1&topMethod=bst").body == "["+getTaskJson(tasks[0])+"]");
    check("Invalid filter ID", get("tagId=abc").statusCode == 400);
    check("Unknown filter ID", get("tagId=99").statusCode == 404);
    check("Remove link", link("DELETE",1,2).statusCode == 200 && !taskHasTag(1,2));
    check("Remove absent link", link("DELETE",1,2).statusCode == 404);
    check("Tag delete cascades", req("DELETE", "/api/tags", "tagId=1").statusCode == 200 && list() == "[]");
    check("Assign before task delete", link("POST",4,2).statusCode == 201);
    check("Graph independent ready", graph().find("\"order\":[2,3,4,1]") != string::npos);
    check("Graph edges", dep(2,1).statusCode == 201 && dep(3,1).statusCode == 201 && dep(4,2).statusCode == 201 && dep(4,3).statusCode == 201);
    check("Blocked status rejected", req("PATCH", "/api/tasks/4/status", "status=true").statusCode == 409 && !tasks[3].status);
    check("Cycle rejected", dep(1,4).statusCode == 409);
    string g = graph();
    check("Graph ready root", g.find(node(1,0,"ready","[]","null")) != string::npos);
    check("Graph level one", g.find(node(2,1,"blocked","[1]","1")) != string::npos);
    check("Graph multiple prerequisites and parent", g.find(node(4,2,"blocked","[2,3]","3")) != string::npos);
    check("Graph order dependencies first", g.find("\"order\":[1,2,3,4]") != string::npos);
    check("Complete prerequisite", req("PATCH", "/api/tasks/1/status", "status=true").statusCode == 200);
    g = graph();
    check("Done node", g.find(node(1,0,"done","[]","null")) != string::npos);
    check("New ready node", g.find(node(2,1,"ready","[]","null")) != string::npos);
    check("Done omitted from recommendations", g.find("\"order\":[2,3,4]") != string::npos);
    check("Complete second prerequisite", req("PATCH", "/api/tasks/2/status", "status=true").statusCode == 200);
    check("Reject unfinished dependency on done task", dep(2,3).statusCode == 409);
    check("Remaining blocker", graph().find(node(4,2,"blocked","[3]","3")) != string::npos);
    check("Reopen prerequisite rejected", req("PATCH", "/api/tasks/1/status", "status=false").statusCode == 409 && tasks[0].status);
    check("Reopen dependent", req("PATCH", "/api/tasks/2/status", "status=false").statusCode == 200);
    check("Reopen prerequisite after dependent", req("PATCH", "/api/tasks/1/status", "status=false").statusCode == 200 && graph().find(node(3,1,"blocked","[1]","1")) != string::npos);
    check("Delete task cleans both relations", req("DELETE", "/api/tasks/4").statusCode == 200 && list()=="[]" && req("GET", "/api/dependencies").body.find("\"taskId\":4")==string::npos);
    check("Graph rejects extra parameters", req("GET", "/api/graph", "", "x=1").statusCode == 400);
    auto import = [&](string body, string type = "application/json") {
        return req("POST", "/api/tasks/import", body, "", type);
    };
    int startId = nextId;
    check("JSON imports tag and forward dependency", import(R"([{"id":50,"name":"After","priority":1,"tags":["Work","a;b"],"dependsOn":[60]},{"id":60,"name":"Before","priority":2,"tags":["work"]}])").statusCode == 201);
    check("Import remaps IDs", findTaskById(startId) && findTaskById(startId+1) && !findTaskById(50));
    check("Imported graph blocks", !canCompleteTask(startId) && canCompleteTask(startId+1));
    check("Imported tags reused case insensitive", taskHasTag(startId,3) && taskHasTag(startId+1,3) && taskHasTag(startId,4));
    int beforeCount = taskCount, beforeId = nextId;
    string beforeGraph = graph(), beforeTags = req("GET", "/api/tags").body, beforeLinks = list();
    auto cycle = import(R"([{"id":1,"name":"X","priority":1,"tags":["Rollback"],"dependsOn":[2]},{"id":2,"name":"Y","priority":1,"dependsOn":[1]}])");
    check("Import cycle rolls back all", cycle.statusCode == 409 && taskCount == beforeCount && nextId == beforeId && graph() == beforeGraph && req("GET", "/api/tags").body == beforeTags && list() == beforeLinks);
    auto bad = import(R"([{"name":"X","priority":1,"tags":["Rollback"]},{"name":"Y","priority":1,"dependsOn":[900]}])");
    check("Import missing reference and record", bad.statusCode == 400 && bad.body.find("\"record\":2") != string::npos && taskCount == beforeCount && list() == beforeLinks && req("GET", "/api/tags").body == beforeTags);
    check("Import rejects done with unfinished prerequisite", import(R"([{"id":1,"name":"Done","priority":1,"status":true,"dependsOn":[2]},{"id":2,"name":"Todo","priority":1}])").statusCode == 409 && taskCount == beforeCount);
    check("Duplicate file IDs rejected", import(R"([{"id":1,"name":"X","priority":1},{"id":1,"name":"Y","priority":1}])").statusCode == 400 && taskCount == beforeCount);
    check("CSV imports tags and dependencies", import("id,name,priority,tags,dependsOn\n10,X,1,Work;New,20\n20,Y,2,New,", "text/csv").statusCode == 201);
    check("CSV linked and IDs restored on prior failures", !canCompleteTask(beforeId) && taskHasTag(beforeId,3) && taskHasTag(beforeId,5) && taskHasTag(beforeId+1,5));
    check("Imported dependency cannot be bypassed", req("PATCH", "/api/tasks/"+to_string(beforeId)+"/status", "status=true").statusCode == 409);
    cout << "Tags/Graph: " << passed << '/' << total << '\n';
    return passed == total ? 0 : 1;
}
