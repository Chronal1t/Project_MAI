#include "tasks.h"

Task tasks[MAX_TASKS];
int taskCount = 0;
int nextId = 1;

static string escapeJson(const string& str) {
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
                }
                else {
                    result += static_cast<char>(c);
                }
                break;
        }
    }
    return result;
}

Task* findTaskById(int id) {
    for (int i = 0; i < taskCount; ++i) {
        if (tasks[i].id == id) return &tasks[i];
    }
    return nullptr;
}

bool deleteTaskById(int id) {
    for (int i = 0; i < taskCount; ++i) {
        if (tasks[i].id == id) {
            for (int j = i; j < taskCount - 1; ++j) {
                tasks[j] = tasks[j + 1];
            }
            tasks[--taskCount] = Task{};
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
        if (i != 0) json += ",";
        json += getTaskJson(arr[i]);
    }
    return json + "]";
}

int filterTasks(const Task arr[], int count, optional<bool> status, int priority,
                Task result[], const string& query) {
    int foundCount = 0;
    for (int i = 0; i < count; ++i) {
        if (!query.empty() && arr[i].name.find(query) == string::npos) continue;
        if (status.has_value() && arr[i].status != *status) continue;
        if (priority != 0 && arr[i].priority != priority) continue;
        result[foundCount++] = arr[i];
    }
    return foundCount;
}
