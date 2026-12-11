#include "exporter.h"
#include "tasks.h"
#include "tags.h"
#include "graph.h"

using namespace std;

namespace {
string csvCell(const string& value) {
    string out = "\"";
    for (char c : value) {
        if (c == '"') {
            out += '"';
        }
        out += c;
    }
    return out + '"';
}
} // namespace
HttpResponse handleExportTasks(const HttpRequest& req) {
    map<string, string> p;
    if (!parseParams(req.query, p) || p.size() != 1 || !p.count("format") ||
        (p["format"] != "csv" && p["format"] != "json")) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    bool isJson = p["format"] == "json";
    HttpResponse res;
    res.contentType = isJson ? "application/json; charset=utf-8" : "text/csv; charset=utf-8";
    res.headers["Content-Disposition"] =
        isJson ? "attachment; filename=tasks.json" : "attachment; filename=tasks.csv";
    res.body = isJson ? "[" : "id,name,priority,status,deadline,tagsJson,dependsOn\r\n";
    for (int i = 0; i < taskCount; ++i) {
        const Task& t = tasks[i];
        string tags = exportTaskTags(t.id);
        if (isJson) {
            if (i) {
                res.body += ',';
            }
            string row = getTaskJson(t);
            row.pop_back();
            res.body += row + ",\"tags\":" + tags +
                        ",\"dependsOn\":" + exportTaskDependencies(t.id, true) + "}";
        } else {
            res.body += to_string(t.id) + "," + csvCell(t.name) + "," + to_string(t.priority) +
                        "," + (t.status ? "true" : "false") + "," +
                        csvCell(t.deadline.value_or("")) + "," + csvCell(tags) + "," +
                        csvCell(exportTaskDependencies(t.id, false)) + "\r\n";
        }
    }
    if (isJson) {
        res.body += ']';
    }
    return res;
}
