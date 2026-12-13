#include <stdexcept>
#include "database.h"
#include "tags.h"
#include "tasks.h"
#include "validation.h"
#include <limits>
#include <memory>
#include <utility>

using namespace std;

namespace {
struct Tag {
    int id;
    string name;
};
struct TaskTag {
    int taskId;
    int tagId;
};
constexpr int MAX_TAGS = 1000;
constexpr int MAX_TASK_TAGS = 10000;
struct TagWorkspace {
    std::unique_ptr<Tag[]> tags{new Tag[MAX_TAGS]};
    std::unique_ptr<TaskTag[]> links{new TaskTag[MAX_TASK_TAGS]};
    int tagCount = 0, linkCount = 0, nextTagId = 1;
};
thread_local TagWorkspace active;
thread_local map<int, TagWorkspace> workspaces;
thread_local auto& tags = active.tags;
thread_local auto& links = active.links;
thread_local int& tagCount = active.tagCount;
thread_local int& linkCount = active.linkCount;
thread_local int& nextTagId = active.nextTagId;

int tagIndex(int id) {
    for (int i = 0; i < tagCount; ++i) {
        if (tags[i].id == id) {
            return i;
        }
    }
    return -1;
}
int linkIndex(int taskId, int tagId) {
    for (int i = 0; i < linkCount; ++i) {
        if (links[i].taskId == taskId && links[i].tagId == tagId) {
            return i;
        }
    }
    return -1;
}
HttpResponse json(const string& body, int code = 200) {
    HttpResponse res;
    res.statusCode = code;
    res.contentType = "application/json";
    res.body = body;
    return res;
}
string tagJson(const Tag& tag) {
    return "{\"id\":" + to_string(tag.id) + ",\"name\":\"" + escapeJson(tag.name) + "\"}";
}
string tagsJson() {
    string result = "[";
    for (int i = 0; i < tagCount; ++i) {
        if (i) {
            result += ',';
        }
        result += tagJson(tags[i]);
    }
    return result + "]";
}
string linksJson() {
    string result = "[";
    for (int i = 0; i < linkCount; ++i) {
        if (i) {
            result += ',';
        }
        result += "{\"taskId\":" + to_string(links[i].taskId) +
                  ",\"tagId\":" + to_string(links[i].tagId) + "}";
    }
    return result + "]";
}
} // namespace

void swapTagWorkspace(int id) {
    std::swap(active, workspaces[id]);
}
void discardTagWorkspace(int id) {
    workspaces.erase(id);
}
string exportTaskTags(int taskId) {
    string result = "[";
    for (int i = 0; i < linkCount; ++i) {
        if (links[i].taskId == taskId) {
            int j = tagIndex(links[i].tagId);
            if (j < 0) {
                continue;
            }
            if (result.size() > 1) {
                result += ',';
            }
            result += "\"" + escapeJson(tags[j].name) + "\"";
        }
    }
    return result + "]";
}
TagImportCheckpoint tagImportCheckpoint() {
    return {tagCount, linkCount, nextTagId};
}
void rollbackTagImport(TagImportCheckpoint checkpoint) {
    while (tagCount > checkpoint.tagCount) {
        tags[--tagCount] = Tag{};
    }
    linkCount = checkpoint.linkCount;
    nextTagId = checkpoint.nextTagId;
}
bool importTaskTag(int taskId, const string& value) {
    if (!isValidTitle(value)) {
        return false;
    }
    size_t first = value.find_first_not_of(' ');
    string name = value.substr(first, value.find_last_not_of(' ') - first + 1);
    int id = 0;
    for (int i = 0; i < tagCount; ++i) {
        if (lowerName(tags[i].name) == lowerName(name)) {
            id = tags[i].id;
            break;
        }
    }
    if (!id) {
        if (tagCount == MAX_TAGS || nextTagId == numeric_limits<int>::max()) {
            return false;
        }
        id = nextTagId++;
        tags[tagCount++] = {id, name};
    }
    if (linkIndex(taskId, id) >= 0) {
        return true;
    }
    if (linkCount == MAX_TASK_TAGS) {
        return false;
    }
    links[linkCount++] = {taskId, id};
    return true;
}
bool tagExists(int tagId) {
    return tagIndex(tagId) >= 0;
}
bool taskHasTag(int taskId, int tagId) {
    return linkIndex(taskId, tagId) >= 0;
}
void removeTaskTags(int taskId) {
    for (int i = 0; i < linkCount;) {
        if (links[i].taskId == taskId) {
            links[i] = links[--linkCount];
        } else {
            ++i;
        }
    }
}

HttpResponse handleTags(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.method == "GET") {
        return json(tagsJson());
    }
    if (req.method != "POST" && req.method != "DELETE") {
        return makeErrorResponse(405, "Method not allowed");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> params;
    if (!parseParams(req.body, params) || params.size() != 1) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.method == "POST") {
        if (!params.count("name")) {
            return makeErrorResponse(400, "Invalid parameters");
        }
        string name = params.at("name");
        if (!isValidTitle(name)) {
            return makeErrorResponse(400, "Invalid tag name");
        }
        name = name.substr(name.find_first_not_of(' '),
                           name.find_last_not_of(' ') - name.find_first_not_of(' ') + 1);
        for (int i = 0; i < tagCount; ++i) {
            if (lowerName(tags[i].name) == lowerName(name)) {
                return makeErrorResponse(409, "Tag exists");
            }
        }
        if (tagCount == MAX_TAGS || nextTagId == numeric_limits<int>::max()) {
            return makeErrorResponse(409, "Tag limit reached");
        }
#ifdef TASKMANAGER_POSTGRES
        auto id = storage::createTag(database::connection(), database::scope(), name);
        if (!id) return makeErrorResponse(409, "Tag exists");
        tags[tagCount++] = {*id, name};
#else
        tags[tagCount++] = {nextTagId++, name};
#endif
        return json(tagJson(tags[tagCount - 1]), 201);
    }
    if (!params.count("tagId") || !isValidId(params.at("tagId"))) {
        return makeErrorResponse(400, "Invalid ID");
    }
    int id = stoi(params.at("tagId"));
    int index = tagIndex(id);
    if (index < 0) {
        return makeErrorResponse(404, "Tag not found");
    }
#ifdef TASKMANAGER_POSTGRES
    if (!storage::deleteTag(database::connection(), database::scope(), id)) return makeErrorResponse(404, "Tag not found");
#endif
    // Удаляем связи, как ON DELETE CASCADE в PostgreSQL.
    for (int i = 0; i < linkCount;) {
        if (links[i].tagId == id) {
            links[i] = links[--linkCount];
        } else {
            ++i;
        }
    }
    tags[index] = tags[--tagCount];
    tags[tagCount] = Tag{};
    return json("{\"status\":\"ok\"}");
}

HttpResponse handleTaskTags(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.method == "GET") {
        return json(linksJson());
    }
    if (req.method != "POST" && req.method != "DELETE") {
        return makeErrorResponse(405, "Method not allowed");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    map<string, string> params;
    if (!parseParams(req.body, params) || params.size() != 2 || !params.count("taskId") ||
        !params.count("tagId") || !isValidId(params.at("taskId")) ||
        !isValidId(params.at("tagId"))) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    int taskId = stoi(params.at("taskId")), tagId = stoi(params.at("tagId"));
    if (!findTaskById(taskId)) {
        return makeErrorResponse(404, "Task not found");
    }
    if (!tagExists(tagId)) {
        return makeErrorResponse(404, "Tag not found");
    }
    int index = linkIndex(taskId, tagId);
    if (req.method == "DELETE") {
        if (index < 0) {
            return makeErrorResponse(404, "Task tag not found");
        }
#ifdef TASKMANAGER_POSTGRES
        if (!storage::removeTaskTag(database::connection(), database::scope(), taskId, tagId)) return makeErrorResponse(404, "Task tag not found");
#endif
        links[index] = links[--linkCount];
        return json("{\"status\":\"ok\"}");
    }
    if (index >= 0) {
        return makeErrorResponse(409, "Task tag exists");
    }
    if (linkCount == MAX_TASK_TAGS) {
        return makeErrorResponse(409, "Task tag limit reached");
    }
#ifdef TASKMANAGER_POSTGRES
    auto result = storage::addTaskTag(database::connection(), database::scope(), taskId, tagId);
    if (result != storage::TagLinkResult::Added) return makeErrorResponse(409, "Task tag rejected");
#endif
    links[linkCount++] = {taskId, tagId};
    return json("{\"status\":\"ok\"}", 201);
}

#ifdef TASKMANAGER_POSTGRES
void loadDatabaseTags() {
    auto tagsFromDb = storage::listTags(database::connection(), database::scope());
    auto linksFromDb = storage::listTaskTags(database::connection(), database::scope());
    if (tagsFromDb.size() > MAX_TAGS || linksFromDb.size() > MAX_TASK_TAGS) throw std::runtime_error("Tag limit exceeded in database");
    tagCount = 0; linkCount = 0; nextTagId = 1;
    for (const auto& tag : tagsFromDb) {
        tags[tagCount++] = {tag.id, tag.name};
        if (tag.id >= nextTagId) {
            if (tag.id == numeric_limits<int>::max()) throw std::runtime_error("Tag ID limit reached");
            nextTagId = tag.id + 1;
        }
    }
    for (const auto& link : linksFromDb) links[linkCount++] = {link.taskId, link.tagId};
}
#endif
