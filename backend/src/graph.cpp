#include <stdexcept>
#include "database.h"
#include "graph.h"
#include "tasks.h"
#include "validation.h"
#include "algorithms/sort/Addition.h"
#include <memory>
#include <utility>

using namespace std;

namespace {
struct Edge {
    int task;
    int prerequisite;
};
constexpr int MAX_EDGES = 10000;
struct GraphWorkspace {
    std::unique_ptr<Edge[]> edges{new Edge[MAX_EDGES]};
    int count = 0;
};
thread_local GraphWorkspace active;
thread_local map<int, GraphWorkspace> workspaces;
thread_local auto& edges = active.edges;
thread_local int& edgeCount = active.count;

// Список смежности в обе стороны; размер O(V+E), а не V^2.
struct Graph {
    int n = taskCount, count = 0;
    struct Arc {
        int from, to, nextOut, nextIn;
    };
    std::unique_ptr<Arc[]> arcs{new Arc[MAX_EDGES]};
    std::unique_ptr<int[]> out{new int[n]}, in{new int[n]};
    map<int, int> indices;
    Graph() {
        for (int i = 0; i < n; ++i) {
            out[i] = in[i] = -1;
            indices.emplace(tasks[i].id, i);
        }
        for (int i = 0; i < edgeCount; ++i) {
            int a = index(edges[i].task), b = index(edges[i].prerequisite);
            if (a >= 0 && b >= 0) {
                add(b, a);
            }
        }
    }
    int index(int id) const {
        auto it = indices.find(id);
        if (it == indices.end()) {
            return -1;
        }
        return it->second;
    }
    bool has(int from, int to) const {
        for (int e = out[from]; e >= 0; e = arcs[e].nextOut) {
            if (arcs[e].to == to) {
                return true;
            }
        }
        return false;
    }
    void add(int from, int to) {
        arcs[count] = {from, to, out[from], in[to]};
        out[from] = in[to] = count++;
    }
    bool cyclic() const {
        if (!count) {
            return false;
        }
        // Сохраняем исходный DFS команды для небольших графов.
        if (n <= 1000) {
            std::unique_ptr<int[]> matrix(new int[static_cast<size_t>(n) * n]{});
            std::unique_ptr<int*[]> rows(new int*[n]);
            for (int i = 0; i < n; ++i) {
                rows[i] = matrix.get() + static_cast<size_t>(i) * n;
            }
            for (int e = 0; e < count; ++e) {
                rows[arcs[e].from][arcs[e].to] = 1;
            }
            return Addit(rows.get(), n);
        }
        // Большие графы: итеративный DFS с тремя цветами, без глубокой рекурсии.
        std::unique_ptr<unsigned char[]> color(new unsigned char[n]{});
        std::unique_ptr<int[]> stack(new int[n]), cursor(new int[n]);
        for (int root = 0; root < n; ++root) {
            if (color[root]) {
                continue;
            }
            int depth = 0;
            stack[0] = root;
            cursor[0] = out[root];
            color[root] = 1;
            while (depth >= 0) {
                int v = stack[depth], e = cursor[depth];
                if (e < 0) {
                    color[v] = 2;
                    --depth;
                    continue;
                }
                cursor[depth] = arcs[e].nextOut;
                int to = arcs[e].to;
                if (color[to] == 1) {
                    return true;
                }
                if (!color[to]) {
                    color[to] = 1;
                    ++depth;
                    stack[depth] = to;
                    cursor[depth] = out[to];
                }
            }
        }
        return false;
    }
};
HttpResponse json(const string& body, int code = 200) {
    HttpResponse r;
    r.contentType = "application/json";
    r.statusCode = code;
    r.body = body;
    return r;
}
string edgeJson() {
    string s = "[";
    for (int i = 0; i < edgeCount; ++i) {
        if (i) {
            s += ",";
        }
        s += "{\"taskId\":" + to_string(edges[i].task) +
             ",\"dependsOnId\":" + to_string(edges[i].prerequisite) + "}";
    }
    return s + "]";
}
bool better(int a, int b) {
    return tasks[a].priority < tasks[b].priority ||
           (tasks[a].priority == tasks[b].priority && tasks[a].id < tasks[b].id);
}
// Куча хранит индексы задач. В корне находится задача с высшим приоритетом.
void heapPush(int heap[], int& size, int vertex) {
    int position = size;
    size++;
    while (position > 0) {
        int parent = (position - 1) / 2;
        if (!better(vertex, heap[parent])) {
            break;
        }
        heap[position] = heap[parent];
        position = parent;
    }
    heap[position] = vertex;
}

int heapPop(int heap[], int& size) {
    int result = heap[0];
    size--;
    int last = heap[size];
    int position = 0;
    while (position * 2 + 1 < size) {
        int child = position * 2 + 1;
        if (child + 1 < size && better(heap[child + 1], heap[child])) {
            child++;
        }
        if (!better(heap[child], last)) {
            break;
        }
        heap[position] = heap[child];
        position = child;
    }
    if (size > 0) {
        heap[position] = last;
    }
    return result;
}

bool includeVertex(int index, bool unfinishedOnly) {
    return !unfinishedOnly || !tasks[index].status;
}

// Топологический порядок: в кучу попадают только вершины без предшественников.
int buildOrder(const Graph& graph, bool unfinishedOnly, int order[], int levels[]) {
    int n = graph.n;
    int remaining = 0;
    int size = 0;
    int count = 0;
    std::unique_ptr<int[]> degree(new int[n]{});
    std::unique_ptr<int[]> heap(new int[n]);
    for (int i = 0; i < n; ++i) {
        if (includeVertex(i, unfinishedOnly)) {
            ++remaining;
        }
        if (levels) {
            levels[i] = 0;
        }
    }
    for (int e = 0; e < graph.count; ++e) {
        auto a = graph.arcs[e];
        if (includeVertex(a.from, unfinishedOnly) && includeVertex(a.to, unfinishedOnly)) {
            ++degree[a.to];
        }
    }
    for (int i = 0; i < n; ++i) {
        if (includeVertex(i, unfinishedOnly) && !degree[i]) {
            heapPush(heap.get(), size, i);
        }
    }
    while (size) {
        int v = heapPop(heap.get(), size);
        order[count++] = v;
        for (int e = graph.out[v]; e >= 0; e = graph.arcs[e].nextOut) {
            int to = graph.arcs[e].to;
            if (!includeVertex(to, unfinishedOnly)) {
                continue;
            }
            if (levels && levels[to] < levels[v] + 1) {
                levels[to] = levels[v] + 1;
            }
            if (--degree[to] == 0) {
                heapPush(heap.get(), size, to);
            }
        }
    }
    if (count != remaining) {
        return -1;
    }
    return count;
}
} // namespace
void swapGraphWorkspace(int id) {
    std::swap(active, workspaces[id]);
}
void discardGraphWorkspace(int id) {
    workspaces.erase(id);
}
string exportTaskDependencies(int id, bool jsonFormat) {
    string result;
    for (int i = 0; i < edgeCount; ++i) {
        if (edges[i].task == id) {
            if (!result.empty()) {
                result += jsonFormat ? ',' : ';';
            }
            result += to_string(edges[i].prerequisite);
        }
    }
    return jsonFormat ? "[" + result + "]" : result;
}
string importDependencies(const ImportedDependency dependencies[], int count, int& badIndex) {
    badIndex = -1;
    if (count > MAX_EDGES - edgeCount) {
        return "Dependency limit reached";
    }
    if (!count) {
        return "";
    }
    Graph graph;
    for (int k = 0; k < count; ++k) {
        int a = graph.index(dependencies[k].taskId), b = graph.index(dependencies[k].dependsOnId);
        badIndex = k;
        if (a < 0 || b < 0) {
            return "Task not found";
        }
        if (graph.has(b, a)) {
            return "Dependency exists";
        }
        if (tasks[a].status && !tasks[b].status) {
            return "Completed task dependency";
        }
        graph.add(b, a);
    }
    badIndex = -1;
    if (graph.cyclic()) {
        return "Dependency cycle";
    }
    for (int k = 0; k < count; ++k) {
        edges[edgeCount++] = {dependencies[k].taskId, dependencies[k].dependsOnId};
    }
    return "";
}
bool canCompleteTask(int id) {
    for (int i = 0; i < edgeCount; ++i) {
        if (edges[i].task == id) {
            Task* before = findTaskById(edges[i].prerequisite);
            if (!before || !before->status) {
                return false;
            }
        }
    }
    return true;
}
bool canReopenTask(int id) {
    for (int i = 0; i < edgeCount; ++i) {
        if (edges[i].prerequisite == id) {
            Task* after = findTaskById(edges[i].task);
            if (after && after->status) {
                return false;
            }
        }
    }
    return true;
}
void removeTaskDependencies(int id) {
    for (int i = 0; i < edgeCount;) {
        if (edges[i].task == id || edges[i].prerequisite == id) {
            edges[i] = edges[--edgeCount];
        } else {
            ++i;
        }
    }
}
HttpResponse handleDependencies(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.method == "GET") {
        return json(edgeJson());
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> p;
    if (!parseParams(req.body, p) || p.size() != 2 || !p.count("taskId") ||
        !p.count("dependsOnId") || !isValidId(p["taskId"]) || !isValidId(p["dependsOnId"])) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    int a = stoi(p["taskId"]), b = stoi(p["dependsOnId"]);
    if (!findTaskById(a) || !findTaskById(b)) {
        return makeErrorResponse(404, "Task not found");
    }
    int pos = -1;
    for (int k = 0; k < edgeCount; ++k) {
        if (edges[k].task == a && edges[k].prerequisite == b) {
            pos = k;
            break;
        }
    }
    if (req.method == "DELETE") {
        if (pos < 0) {
            return makeErrorResponse(404, "Dependency not found");
        }
#ifdef TASKMANAGER_POSTGRES
        if (!storage::removeTaskDependency(database::connection(), database::scope(), a, b)) return makeErrorResponse(404, "Dependency not found");
#endif
        edges[pos] = edges[--edgeCount];
        return json(edgeJson());
    }
    if (req.method != "POST") {
        return makeErrorResponse(405, "Method not allowed");
    }
    ImportedDependency dep{a, b};
    int bad;
    string error = importDependencies(&dep, 1, bad);
    if (!error.empty()) {
        return makeErrorResponse(409, error);
    }
#ifdef TASKMANAGER_POSTGRES
    auto result = storage::addTaskDependency(database::connection(), database::scope(), a, b);
    if (result != storage::DependencyResult::Added) return makeErrorResponse(409, "Dependency rejected");
#endif
    return json(edgeJson(), 201);
}
HttpResponse handleRecommendations(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    Graph graph;
    std::unique_ptr<int[]> order(new int[taskCount]);
    int count = buildOrder(graph, true, order.get(), nullptr);
    if (count < 0) {
        return makeErrorResponse(409, "Dependency cycle");
    }
    string result = "[";
    for (int i = 0; i < count; ++i) {
        if (i) {
            result += ',';
        }
        result += getTaskJson(tasks[order[i]]);
    }
    return json(result + "]");
}
HttpResponse handleGraph(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    Graph graph;
    std::unique_ptr<int[]> levels(new int[taskCount]), fullOrder(new int[taskCount]),
        order(new int[taskCount]), rank(new int[taskCount]{});
    if (buildOrder(graph, false, fullOrder.get(), levels.get()) < 0) {
        return makeErrorResponse(409, "Dependency cycle");
    }
    int count = buildOrder(graph, true, order.get(), nullptr);
    if (count < 0) {
        return makeErrorResponse(409, "Dependency cycle");
    }
    for (int i = 0; i < count; ++i) {
        rank[order[i]] = i + 1;
    }
    string result = "{\"nodes\":[";
    for (int i = 0; i < taskCount; ++i) {
        if (i) {
            result += ',';
        }
        string blockers = "[";
        int parent = -1;
        // Индексы предшественников в порядке исходного массива (как прежняя матрица).
        std::map<int, bool> sorted;
        for (int e = graph.in[i]; e >= 0; e = graph.arcs[e].nextIn) {
            int j = graph.arcs[e].from;
            if (!tasks[j].status) {
                sorted.emplace(j, true);
            }
        }
        for (auto item : sorted) {
            int j = item.first;
            if (blockers.size() > 1) {
                blockers += ',';
            }
            blockers += to_string(tasks[j].id);
            if (parent < 0 || rank[j] > rank[parent]) {
                parent = j;
            }
        }
        string state;
        if (tasks[i].status) {
            state = "done";
        } else if (parent < 0) {
            state = "ready";
        } else {
            state = "blocked";
        }
        result += "{\"task\":" + getTaskJson(tasks[i]) + ",\"level\":" + to_string(levels[i]) +
                  ",\"state\":\"" + state + "\",\"blockers\":" + blockers + "]";
        result += ",\"parentId\":" +
                  (tasks[i].status || parent < 0 ? string("null") : to_string(tasks[parent].id)) +
                  "}";
    }
    result += "],\"edges\":" + edgeJson() + ",\"order\":[";
    for (int i = 0; i < count; ++i) {
        if (i) {
            result += ',';
        }
        result += to_string(tasks[order[i]].id);
    }
    return json(result + "]}");
}

#ifdef TASKMANAGER_POSTGRES
void loadDatabaseDependencies() {
    auto rows = storage::listTaskDependencies(database::connection(), database::scope());
    if (rows.size() > MAX_EDGES) throw std::runtime_error("Dependency limit exceeded in database");
    edgeCount = 0;
    for (const auto& edge : rows) edges[edgeCount++] = {edge.taskId, edge.dependsOnId};
}
#endif
