#include "graph.h"
#include "tasks.h"
#include "validation.h"
#include "algorithms/sort/Addition.h"
#include <memory>

namespace {
struct Edge { int task; int prerequisite; };
constexpr int MAX_EDGES=10000;
Edge edges[MAX_EDGES];int edgeCount=0;
int indexOf(int id){for(int i=0;i<taskCount;++i)if(tasks[i].id==id)return i;return -1;}
struct Matrix {
    int n;
    std::unique_ptr<int[]> data;
    std::unique_ptr<int*[]> rows;
    Matrix():n(taskCount),data(new int[n*n]{}),rows(new int*[n]){
        for(int i=0;i<n;++i)rows[i]=data.get()+i*n;
        for(int i=0;i<edgeCount;++i){int a=indexOf(edges[i].task),b=indexOf(edges[i].prerequisite);if(a>=0&&b>=0)rows[b][a]=1;}
    }
};
HttpResponse json(const string& body,int code=200){HttpResponse r;r.contentType="application/json";r.statusCode=code;r.body=body;return r;}
string edgeJson(){string s="[";for(int i=0;i<edgeCount;++i){if(i)s+=",";s+="{\"taskId\":"+to_string(edges[i].task)+",\"dependsOnId\":"+to_string(edges[i].prerequisite)+"}";}return s+"]";}
// Топологический порядок: сначала доступные вершины с лучшим приоритетом.
int buildOrder(const Matrix& matrix, bool unfinishedOnly, int order[], int levels[]) {
    int n = matrix.n;
    int degree[MAX_TASKS] = {};
    bool used[MAX_TASKS] = {};
    int remaining = 0;
    for (int i = 0; i < n; ++i) {
        used[i] = unfinishedOnly && tasks[i].status;
        if (!used[i]) ++remaining;
        if (levels) levels[i] = 0;
    }
    for (int i = 0; i < n; ++i)
        if (!used[i]) for (int j = 0; j < n; ++j)
            if (!used[j] && matrix.rows[i][j]) ++degree[j];
    int count = 0;
    while (count < remaining) {
        int best = -1;
        for (int i = 0; i < n; ++i)
            if (!used[i] && degree[i] == 0 &&
                (best < 0 || tasks[i].priority < tasks[best].priority ||
                 (tasks[i].priority == tasks[best].priority && tasks[i].id < tasks[best].id))) best = i;
        if (best < 0) return -1;
        used[best] = true;
        order[count++] = best;
        for (int j = 0; j < n; ++j) {
            if (!used[j] && matrix.rows[best][j]) {
                --degree[j];
                if (levels && levels[j] < levels[best] + 1) levels[j] = levels[best] + 1;
            }
        }
    }
    return count;
}

}
string importDependencies(const ImportedDependency dependencies[], int count, int& badIndex) {
    badIndex = -1;
    if (count > MAX_EDGES - edgeCount) return "Dependency limit reached";
    if (!count) return "";
    Matrix matrix;
    for (int k = 0; k < count; ++k) {
        int a = indexOf(dependencies[k].taskId), b = indexOf(dependencies[k].dependsOnId);
        badIndex = k;
        if (a < 0 || b < 0) return "Task not found";
        if (matrix.rows[b][a]) return "Dependency exists";
        if (tasks[a].status && !tasks[b].status) return "Completed task dependency";
        matrix.rows[b][a] = 1;
    }
    badIndex = -1;
    if (Addit(matrix.rows.get(), matrix.n)) return "Dependency cycle";
    for (int k = 0; k < count; ++k)
        edges[edgeCount++] = {dependencies[k].taskId, dependencies[k].dependsOnId};
    return "";
}
bool canCompleteTask(int id) {
    for (int i = 0; i < edgeCount; ++i) {
        if (edges[i].task != id) continue;
        Task* before = findTaskById(edges[i].prerequisite);
        if (!before || !before->status) return false;
    }
    return true;
}
bool canReopenTask(int id) {
    for (int i = 0; i < edgeCount; ++i) {
        if (edges[i].prerequisite != id) continue;
        Task* after = findTaskById(edges[i].task);
        if (after && after->status) return false;
    }
    return true;
}
void removeTaskDependencies(int id){for(int i=0;i<edgeCount;){if(edges[i].task==id||edges[i].prerequisite==id)edges[i]=edges[--edgeCount];else ++i;}}
HttpResponse handleDependencies(const HttpRequest& req){
    if(!req.query.empty())return makeErrorResponse(400,"Invalid parameters");
    if(req.method=="GET")return json(edgeJson());
    if(!isFormRequest(req))return makeErrorResponse(415,"Unsupported media type");
    map<string,string> p;if(!parseParams(req.body,p)||p.size()!=2||!p.count("taskId")||!p.count("dependsOnId")||!isValidId(p["taskId"])||!isValidId(p["dependsOnId"]))return makeErrorResponse(400,"Invalid parameters");
    int a=stoi(p["taskId"]),b=stoi(p["dependsOnId"]),i=indexOf(a),j=indexOf(b);
    if(i<0||j<0)return makeErrorResponse(404,"Task not found");
    int pos=-1;for(int k=0;k<edgeCount;++k)if(edges[k].task==a&&edges[k].prerequisite==b){pos=k;break;}
    if(req.method=="DELETE"){if(pos<0)return makeErrorResponse(404,"Dependency not found");edges[pos]=edges[--edgeCount];return json(edgeJson());}
    if(req.method!="POST")return makeErrorResponse(405,"Method not allowed");
    if(pos>=0)return makeErrorResponse(409,"Dependency exists");
    if(tasks[i].status && !tasks[j].status)return makeErrorResponse(409,"Completed task dependency");
    if(edgeCount==MAX_EDGES)return makeErrorResponse(409,"Dependency limit reached");
    Matrix matrix;matrix.rows[j][i]=1;
    if(Addit(matrix.rows.get(),matrix.n))return makeErrorResponse(409,"Dependency cycle");
    edges[edgeCount++]={a,b};return json(edgeJson(),201);
}
HttpResponse handleRecommendations(const HttpRequest& req) {
    if (!req.query.empty()) return makeErrorResponse(400, "Invalid parameters");
    Matrix matrix;
    int order[MAX_TASKS];
    int count = buildOrder(matrix, true, order, nullptr);
    if (count < 0) return makeErrorResponse(409, "Dependency cycle");
    string result = "[";
    for (int i = 0; i < count; ++i) {
        if (i) result += ',';
        result += getTaskJson(tasks[order[i]]);
    }
    return json(result + "]");
}

HttpResponse handleGraph(const HttpRequest& req) {
    if (!req.query.empty()) return makeErrorResponse(400, "Invalid parameters");
    Matrix matrix;
    int levels[MAX_TASKS], fullOrder[MAX_TASKS], order[MAX_TASKS];
    if (buildOrder(matrix, false, fullOrder, levels) < 0)
        return makeErrorResponse(409, "Dependency cycle");
    int count = buildOrder(matrix, true, order, nullptr);
    if (count < 0) return makeErrorResponse(409, "Dependency cycle");
    int rank[MAX_TASKS] = {};
    for (int i = 0; i < count; ++i) rank[order[i]] = i + 1;
    string result = "{\"nodes\":[";
    for (int i = 0; i < taskCount; ++i) {
        if (i) result += ',';
        string blockers = "[";
        int parent = -1;
        for (int j = 0; j < taskCount; ++j) {
            if (!tasks[j].status && matrix.rows[j][i]) {
                if (blockers.size() > 1) blockers += ',';
                blockers += to_string(tasks[j].id);
                if (parent < 0 || rank[j] > rank[parent]) parent = j;
            }
        }
        string state = tasks[i].status ? "done" : parent < 0 ? "ready" : "blocked";
        result += "{\"task\":" + getTaskJson(tasks[i]) + ",\"level\":" + to_string(levels[i]) +
                  ",\"state\":\"" + state + "\",\"blockers\":" + blockers + "]";
        // В дереве одна родительская вершина; остальные связи остаются в графе.
        result += ",\"parentId\":" + (tasks[i].status || parent < 0 ? string("null") : to_string(tasks[parent].id)) + "}";
    }
    result += "],\"edges\":" + edgeJson() + ",\"order\":[";
    for (int i = 0; i < count; ++i) {
        if (i) result += ',';
        result += to_string(tasks[order[i]].id);
    }
    return json(result + "]}");
}
