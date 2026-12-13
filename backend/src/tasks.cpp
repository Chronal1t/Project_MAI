#include "tasks.h"

#include <memory>
#include <map>
#include <utility>
#include <stdexcept>

using namespace std;

namespace {
struct TaskWorkspace {
    std::unique_ptr<Task[]> data{new Task[16]{}};
    int capacity = 16;
    int count = 0;
    int next = 1;
};
thread_local TaskWorkspace active;
thread_local std::map<int, TaskWorkspace> workspaces;
thread_local int activeWorkspaceId = 0;
} // namespace
thread_local Task* tasks = active.data.get();
thread_local int taskCount = 0;
thread_local int nextId = 1;
int currentOwnerId() {
    if (activeWorkspaceId > 0) {
        return activeWorkspaceId;
    }
    return 1;
}
optional<int> currentTeamId() {
    if (activeWorkspaceId < 0) {
        return -activeWorkspaceId;
    }
    return nullopt;
}
void discardTaskWorkspace(int id) {
    workspaces.erase(id);
}
void swapTaskWorkspace(int id) {
    auto& other = workspaces[id];
    active.count = taskCount;
    active.next = nextId;
    std::swap(active, other);
    tasks = active.data.get();
    taskCount = active.count;
    nextId = active.next;
    if (activeWorkspaceId != 0) {
        activeWorkspaceId = 0;
    } else {
        activeWorkspaceId = id;
    }
}
// Указатели на элементы действительны только до расширения массива.
bool reserveTasks(int required) {
    if (required < 0 || required > MAX_TASKS) {
        return false;
    }
    if (required <= active.capacity) {
        return true;
    }
    int capacity = active.capacity;
    while (capacity < required) {
        if (capacity > MAX_TASKS / 2) {
            capacity = MAX_TASKS;
        } else {
            capacity *= 2;
        }
    }
    std::unique_ptr<Task[]> data(new Task[capacity]{});
    for (int i = 0; i < taskCount; ++i) {
        data[i] = std::move(tasks[i]);
    }
    active.data = std::move(data);
    active.capacity = capacity;
    tasks = active.data.get();
    return true;
}

string escapeJson(const string& str) {
    string result;
    const char HEX[] = "0123456789ABCDEF";

    for (unsigned char c : str) {

        switch (c) {
        case '"':
            result += "\\\"";
            break;
        case '\\':
            result += "\\\\";
            break;
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        case '\b':
            result += "\\b";
            break;
        case '\f':
            result += "\\f";
            break;
        default:
            if (c < 32) {
                result += "\\u00";
                result += HEX[c / 16];
                result += HEX[c % 16];
            } else {
                result += static_cast<char>(c);
            }
            break;
        }
    }
    return result;
}

Task* findTaskById(int id) {
    for (int i = 0; i < taskCount; ++i) {
        if (tasks[i].id == id) {
            return &tasks[i];
        }
    }
    return nullptr;
}

bool deleteTaskById(int id) {
    for (int i = 0; i < taskCount; ++i) {
        if (tasks[i].id == id) {
            for (int j = i; j < taskCount - 1; ++j) {
                tasks[j] = tasks[j + 1];
            }
            taskCount--;
            tasks[taskCount] = Task{};
            return true;
        }
    }
    return false;
}

string getTaskJson(const Task& task) {
    string json = "{\"id\":" + to_string(task.id);
    json += ",\"ownerId\":" + (task.ownerId ? to_string(*task.ownerId) : "null");
    json += ",\"teamId\":" + (task.teamId ? to_string(*task.teamId) : "null");
    json += ",\"name\":\"" + escapeJson(task.name) + "\"";
    json += ",\"priority\":" + to_string(task.priority);
    json += ",\"status\":";
    json += task.status ? "true" : "false";
    json += ",\"deadline\":" + (task.deadline ? "\"" + escapeJson(*task.deadline) + "\"" : "null");
    return json + "}";
}

string getTasksJson(const Task arr[], int count) {
    string json = "[";
    for (int i = 0; i < count; ++i) {
        if (i != 0) {
            json += ",";
        }
        json += getTaskJson(arr[i]);
    }
    return json + "]";
}

// Приведение английских и русских букв UTF-8 к нижнему регистру.
string lowerName(string text) {
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 'A' && c <= 'Z') {
            text[i] = static_cast<char>(c + 32);
        } else if (c == 0xD0 && i + 1 < text.size()) {
            unsigned char next = static_cast<unsigned char>(text[i + 1]);
            if (next == 0x81) { // Ё -> ё
                text[i] = static_cast<char>(0xD1);
                text[i + 1] = static_cast<char>(0x91);
            } else if (next >= 0x90 && next <= 0x9F) {
                text[i + 1] = static_cast<char>(next + 32);
            } else if (next >= 0xA0 && next <= 0xAF) {
                text[i] = static_cast<char>(0xD1);
                text[i + 1] = static_cast<char>(next - 32);
            }
            ++i;
        }
    }
    return text;
}

// Последовательный поиск подстроки без готовых алгоритмов поиска.
static bool containsName(const string& name, const string& query) {
    if (query.size() > name.size()) {
        return false;
    }
    for (size_t i = 0; i <= name.size() - query.size(); ++i) {
        size_t j = 0;
        while (j < query.size() && name[i + j] == query[j]) {
            ++j;
        }
        if (j == query.size()) {
            return true;
        }
    }
    return false;
}

int filterTasks(const Task arr[], int count, optional<bool> status, int priority, Task result[],
                const string& query, const string& deadline, const string& deadlineFrom,
                const string& deadlineTo) {
    int foundCount = 0;
    const string normalizedQuery = lowerName(query);

    for (int i = 0; i < count; ++i) {
        const Task& task = arr[i];
        if (status.has_value() && task.status != *status) {
            continue;
        }
        if (priority != 0 && task.priority != priority) {
            continue;
        }
        if (!query.empty() && !containsName(lowerName(task.name), normalizedQuery)) {
            continue;
        }

        if (deadline == "none") {
            if (task.deadline.has_value()) {
                continue;
            }
        } else if (!deadline.empty() || !deadlineFrom.empty() || !deadlineTo.empty()) {
            if (!task.deadline.has_value()) {
                continue;
            }
            // YYYY-MM-DD можно сравнивать как строки.
            if (!deadline.empty() && *task.deadline != deadline) {
                continue;
            }
            if (!deadlineFrom.empty() && *task.deadline < deadlineFrom) {
                continue;
            }
            if (!deadlineTo.empty() && *task.deadline > deadlineTo) {
                continue;
            }
        }

        result[foundCount++] = task;
    }
    return foundCount;
}

string getTaskStatsJson(const Task arr[], int count) {
    int done = 0;
    int byPriority[5] = {};
    for (int i = 0; i < count; ++i) {
        if (arr[i].status) {
            ++done;
        }
        int priority = arr[i].priority;
        if (priority >= 1 && priority <= 5) {
            ++byPriority[priority - 1];
        }
    }

    string json = "{\"total\":" + to_string(count);
    json += ",\"done\":" + to_string(done);
    json += ",\"undone\":" + to_string(count - done);
    json += ",\"byPriority\":{";
    for (int i = 0; i < 5; ++i) {
        if (i != 0) {
            json += ",";
        }
        json += "\"" + to_string(i + 1) + "\":" + to_string(byPriority[i]);
    }
    return json + "}}";
}
