#include "controllers.h"
#include "router.h"
#include "tasks.h"
#include <iostream>
#include <limits>

int total = 0;
int passed = 0;
void check(const char* name, bool condition) {
    ++total;
    if (condition) ++passed;
    cout << (condition ? "[OK]   " : "[FAIL] ") << name << '\n';
}

HttpRequest post(const string& body, const string& type = "application/x-www-form-urlencoded") {
    HttpRequest req;
    req.method = "POST";
    req.path = "/api/tasks";
    req.headers["content-type"] = type;
    req.body = body;
    return req;
}
HttpRequest get(const string& query = "") {
    HttpRequest req;
    req.method = "GET";
    req.path = "/api/tasks";
    req.query = query;
    return req;
}
HttpRequest del(const string& id) {
    HttpRequest req;
    req.method = "DELETE";
    req.path = "/api/tasks/" + id;
    return req;
}

int main() {
    map<string, string> params;
    check("Params: exact key", parseParams("team_id=15&id=3", params) && params["id"] == "3");
    check("Params: separators", parseParams("q=A%26B%3DC+X", params) && params["q"] == "A&B=C X");
    check("Params: Russian", parseParams("q=%D0%90", params) && params["q"] == u8"А");
    check("Params: empty value", parseParams("deadline=", params) && params.count("deadline") == 1 && params["deadline"].empty());
    check("Params: missing value", parseParams("", params) && params.empty());
    check("Params: bad percent", !parseParams("deadline=%ZZ", params) && params.empty());
    check("Params: truncated percent", !parseParams("q=%2", params));
    check("Params: zero byte", !parseParams("q=%00", params));
    check("Params: invalid UTF8", !parseParams("q=%FF", params));
    check("Params: duplicate", !parseParams("id=1&i%64=2", params));
    check("Params: missing equals", !parseParams("deadline", params));
    check("Params: empty key", !parseParams("=value", params));

    HttpRequest req = parseHttpRequest("POST /api/tasks?q=x HTTP/1.1\r\nHost: localhost:8080\r\ncOnTeNt-LeNgTh: 3\r\nCookie: AbC\r\n\r\nabc");
    check("HTTP: request line", req.method == "POST" && req.path == "/api/tasks" && req.query == "q=x");
    check("HTTP: headers and body", req.getHeader("CONTENT-LENGTH") == "3" && req.getHeader("cookie") == "AbC" && req.body == "abc");
    size_t length = 0;
    check("HTTP: content length", getContentLength(req, length) == 0 && length == 3);
    check("HTTP: HTTP/1.0", parseHttpRequest("GET / HTTP/1.0\r\n\r\n").method == "GET");
    check("HTTP: version", parseHttpRequest("GET / BAD\r\nHost: localhost\r\n\r\n").method.empty());
    check("HTTP: missing host", parseHttpRequest("GET / HTTP/1.1\r\n\r\n").method.empty());
    check("HTTP: duplicate header", parseHttpRequest("GET / HTTP/1.1\r\nHost: localhost\r\nhost: localhost\r\n\r\n").method.empty());
    check("HTTP: invalid header name", parseHttpRequest("GET / HTTP/1.1\r\nHost: localhost\r\nX Bad: a\r\n\r\n").method.empty());
    check("HTTP: invalid header value", parseHttpRequest("GET / HTTP/1.1\r\nHost: localhost\r\nX: a\nb\r\n\r\n").method.empty());
    check("HTTP: invalid target", parseHttpRequest("GET abc HTTP/1.1\r\nHost: localhost\r\n\r\n").method.empty());
    check("HTTP: incomplete headers", parseHttpRequest("GET / HTTP/1.1\r\nHost: localhost\r\n").method.empty());
    req.headers.clear();
    check("HTTP: no length", getContentLength(req, length) == 0 && length == 0);
    req.headers["content-length"] = "";
    check("HTTP: empty length", getContentLength(req, length) == 400);
    req.headers["content-length"] = "-1";
    check("HTTP: negative length", getContentLength(req, length) == 400);
    req.headers["content-length"] = "10485760";
    check("HTTP: max length", getContentLength(req, length) == 0 && length == 10485760);
    req.headers["content-length"] = "10485761";
    check("HTTP: too large", getContentLength(req, length) == 413);
    req.headers["content-length"] = "999999999999999999999999999";
    check("HTTP: huge length", getContentLength(req, length) == 413);
    req.headers["transfer-encoding"] = "chunked";
    check("HTTP: transfer encoding", getContentLength(req, length) == 400);
    req.headers.clear(); req.headers["expect"] = "100-continue";
    check("HTTP: expect", getContentLength(req, length) == 417);

    HttpResponse response;
    response.body = u8"А";
    response.headers["X-Test"] = "yes";
    response.headers["content-Length"] = "999";
    response.headers["X-Bad"] = "x\r\nInjected: yes";
    string wire = response.toString();
    check("HTTP response: byte length", wire.find("Content-Length: 2\r\n") != string::npos);
    check("HTTP response: custom header", wire.find("X-Test: yes\r\n") != string::npos);
    check("HTTP response: no duplicate length", wire.find("999") == string::npos);
    check("HTTP response: no injected header", wire.find("Injected:") == string::npos);

    Router router;
    router.add("GET", "/api/tasks", handleGetTasks);
    router.add("POST", "/api/tasks", handlePostTasks);
    router.addPrefix("GET", "/api/tasks/", handleGetTask);
    router.addPrefix("PUT", "/api/tasks/", handlePutTask);
    router.addPrefix("PATCH", "/api/tasks/", handlePatchTaskStatus);
    router.addPrefix("DELETE", "/api/tasks/", handleDeleteTask);
    check("Router: GET", router.dispatch(get()).statusCode == 200);
    HttpRequest missing = get(); missing.path = "/missing";
    check("Router: unknown path", router.dispatch(missing).statusCode == 404);
    check("Static: root", handleGetRoot(get()).statusCode == 200 && !handleGetRoot(get()).body.empty());
    check("Static: css", handleGetCss(get()).statusCode == 200 && !handleGetCss(get()).body.empty());

    taskCount = 0; nextId = 1;
    check("POST: create", router.dispatch(post("name=Learn+C%2B%2B&priority=1")).statusCode == 201 && taskCount == 1);
    check("POST: no deadline", !tasks[0].deadline.has_value());
    check("POST: quoted title", handlePostTasks(post("name=Read+%22A%22+%5C+B&priority=2&deadline=2028-02-29")).statusCode == 201);
    check("POST: content type case and parameters", handlePostTasks(post("name=Learn+SQL&priority=2", "Application/X-WWW-Form-Urlencoded; charset=UTF-8")).statusCode == 201);
    tasks[2].status = true;
    int before = taskCount;
    check("POST: empty title", handlePostTasks(post("name=&priority=1")).statusCode == 400);
    check("POST: spaces", handlePostTasks(post("name=+++&priority=1")).statusCode == 400);
    check("POST: priority", handlePostTasks(post("name=A&priority=99")).statusCode == 400);
    check("POST: deadline", handlePostTasks(post("name=A&priority=1&deadline=2026-02-31")).statusCode == 400);
    check("POST: malformed optional", handlePostTasks(post("name=A&priority=1&deadline=%ZZ")).statusCode == 400);
    check("POST: invalid UTF8", handlePostTasks(post("name=%FF&priority=1")).statusCode == 400);
    check("POST: duplicates", handlePostTasks(post("name=A&name=B&priority=1")).statusCode == 400);
    check("POST: media type", handlePostTasks(post("name=A&priority=1", "application/json")).statusCode == 415);
    check("POST: no unintended creates", taskCount == before);
    check("GET: escaping", handleGetTasks(get()).body.find("Read \\\"A\\\" \\\\ B") != string::npos);
    check("GET: malformed optional", handleGetTasks(get("priority=%ZZ")).statusCode == 400);
    check("GET: status", handleGetTasks(get("status=abc")).statusCode == 400);
    check("GET: priority", handleGetTasks(get("priority=99")).statusCode == 400);
    check("GET: combined no match", handleGetTasks(get("q=Learn&priority=5")).body == "[]");
    string result = handleGetTasks(get("q=Learn&priority=2&status=true")).body;
    check("GET: combined match", result.find("Learn SQL") != string::npos && result.find("Learn C++") == string::npos && result.find("Read") == string::npos);
    check("GET: empty filters", handleGetTasks(get("q=&priority=&status=")).body == getTasksJson(tasks, taskCount));
    check("Model: default owner", tasks[0].ownerId == 1 && !tasks[0].teamId && !tasks[0].status);
    check("Model: JSON null and bool", handleGetTasks(get()).body.find("\"status\":false,\"deadline\":null") != string::npos);
    check("GET: false filter", handleGetTasks(get("status=false")).body.find("Learn SQL") == string::npos);
    HttpRequest single = get(); single.path = "/api/tasks/1";
    check("GET ID: success", router.dispatch(single).body == getTaskJson(tasks[0]));
    single.path = "/api/tasks/9999";
    check("GET ID: absent", router.dispatch(single).statusCode == 404);
    single.path = "/api/tasks/1abc";
    check("GET ID: malformed", router.dispatch(single).statusCode == 400);
    HttpRequest edit = post("name=Updated&priority=4&deadline=2028-02-29");
    edit.method = "PUT"; edit.path = "/api/tasks/1";
    check("PUT: success", router.dispatch(edit).statusCode == 200 && tasks[0].name == "Updated" && tasks[0].priority == 4 && tasks[0].deadline == "2028-02-29");
    check("PUT: identity unchanged", tasks[0].id == 1 && tasks[0].ownerId == 1 && !tasks[0].teamId && !tasks[0].status);
    edit.body = "name=Broken&priority=9";
    check("PUT: invalid, no changes", router.dispatch(edit).statusCode == 400 && tasks[0].name == "Updated" && tasks[0].priority == 4);
    edit.body = "name=Updated&priority=4&deadline=";
    check("PUT: clear deadline", router.dispatch(edit).statusCode == 200 && !tasks[0].deadline);
    edit.body += "&ownerId=999";
    check("PUT: reject owner change", router.dispatch(edit).statusCode == 400 && tasks[0].ownerId == 1);
    edit.path = "/api/tasks/9999";
    check("PUT: missing", router.dispatch(edit).statusCode == 404);
    HttpRequest patch = post("status=true");
    patch.method = "PATCH"; patch.path = "/api/tasks/1/status";
    check("PATCH: complete", router.dispatch(patch).statusCode == 200 && tasks[0].status);
    check("PATCH: idempotent", router.dispatch(patch).statusCode == 200 && tasks[0].status);
    patch.body = "status=abc";
    check("PATCH: invalid status", router.dispatch(patch).statusCode == 400 && tasks[0].status);
    patch.body = "status=false";
    check("PATCH: reopen", router.dispatch(patch).statusCode == 200 && !tasks[0].status);
    patch.path = "/api/tasks/9999/status";
    check("PATCH: missing", router.dispatch(patch).statusCode == 404);
    patch.path = "/api/tasks/1abc/status";
    check("PATCH: malformed id", router.dispatch(patch).statusCode == 400);
    patch.path = "/api/tasks/1/other";
    check("PATCH: malformed path", router.dispatch(patch).statusCode == 400);
    check("POST: cannot set owner", handlePostTasks(post("name=A&priority=1&ownerId=2")).statusCode == 400);
    check("DELETE: bad id", router.dispatch(del("1abc")).statusCode == 400 && taskCount == before);
    check("DELETE: overflow", router.dispatch(del("9999999999999")).statusCode == 400);
    check("DELETE: missing", router.dispatch(del("9999")).statusCode == 404);
    check("DELETE: success", router.dispatch(del("1")).statusCode == 200 && taskCount == before - 1);
    check("DELETE: already deleted", router.dispatch(del("1")).statusCode == 404);
    taskCount = MAX_TASKS;
    check("POST: capacity", handlePostTasks(post("name=A&priority=1")).statusCode == 409 && taskCount == MAX_TASKS);
    taskCount = 0; nextId = numeric_limits<int>::max();
    check("POST: id exhaustion", handlePostTasks(post("name=A&priority=1")).statusCode == 409 && taskCount == 0);
    cout << "\nHTTP/API: " << passed << '/' << total << '\n';
    return total == passed ? 0 : 1;
}
