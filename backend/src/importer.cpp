#include "database.h"
#include "importer.h"
#include "tasks.h"
#include "validation.h"
#include "tags.h"
#include "graph.h"
#include <memory>
#include <limits>

using namespace std;

namespace {
using Fields = map<string, string>;
bool validField(const string& key) {
    return key == "id" || key == "name" || key == "priority" || key == "status" ||
           key == "deadline" || key == "ownerId" || key == "teamId" || key == "tags" ||
           key == "dependsOn";
}
bool readTask(Fields& fields, Task& task) {
    if (!isValidTitle(fields["name"]) || !isValidPriority(fields["priority"]) ||
        !isValidDeadline(fields["deadline"])) {
        return false;
    }
    string status = fields["status"];
    if (!status.empty() && status != "true" && status != "false" && status != "1" &&
        status != "0") {
        return false;
    }
    for (const string key : {"id", "ownerId", "teamId"}) {
        if (!fields[key].empty() && !isValidId(fields[key])) {
            return false;
        }
    }
    auto teamId = currentTeamId();
    task = Task{0,
                teamId ? nullopt : optional<int>(currentOwnerId()),
                teamId,
                fields["name"],
                stoi(fields["priority"]),
                status == "true" || status == "1",
                nullopt};
    if (!fields["deadline"].empty()) {
        task.deadline = fields["deadline"];
    }
    return true;
}
// CSV: кавычки, удвоенные кавычки, CRLF и LF.
bool csvRow(const string& text, size_t& pos, string cells[], int& count) {
    count = 0;
    while (true) {
        if (count == 9) {
            return false;
        }
        string value;
        if (pos < text.size() && text[pos] == '"') {
            ++pos;
            bool closed = false;
            while (pos < text.size()) {
                char c = text[pos++];
                if (c == '"') {
                    if (pos < text.size() && text[pos] == '"') {
                        value += '"';
                        ++pos;
                    } else {
                        closed = true;
                        break;
                    }
                } else {
                    value += c;
                }
            }
            if (!closed) {
                return false;
            }
        } else {
            while (pos < text.size() && text[pos] != ',' && text[pos] != '\n' &&
                   text[pos] != '\r') {
                if (text[pos] == '"') {
                    return false;
                }
                value += text[pos++];
            }
        }
        cells[count++] = value;
        if (pos == text.size()) {
            return true;
        }
        char c = text[pos++];
        if (c == ',') {
            continue;
        }
        if (c == '\r') {
            if (pos < text.size() && text[pos] == '\n') {
                ++pos;
            }
            return true;
        }
        if (c == '\n') {
            return true;
        }
        return false;
    }
}
struct JsonReader {
    const string& s;
    size_t p = 0;
    void ws() {
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) {
            ++p;
        }
    }
    bool take(char c) {
        ws();
        if (p == s.size() || s[p] != c) {
            return false;
        }
        ++p;
        return true;
    }
    bool literal(const string& v) {
        ws();
        if (s.compare(p, v.size(), v) != 0) {
            return false;
        }
        p += v.size();
        return true;
    }
    bool hex(unsigned& v) {
        v = 0;
        for (int i = 0; i < 4; ++i) {
            if (p == s.size()) {
                return false;
            }
            char c = s[p++];
            int d = -1;
            if (c >= '0' && c <= '9') {
                d = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                d = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                d = c - 'A' + 10;
            }
            if (d < 0) {
                return false;
            }
            v = v * 16 + d;
        }
        return true;
    }
    void utf8(string& out, unsigned c) {
        if (c < 128) {
            out += static_cast<char>(c);
        } else if (c < 2048) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 63));
        } else if (c < 65536) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 63));
            out += static_cast<char>(0x80 | (c & 63));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 63));
            out += static_cast<char>(0x80 | ((c >> 6) & 63));
            out += static_cast<char>(0x80 | (c & 63));
        }
    }
    bool quoted(string& out) {
        if (!take('"')) {
            return false;
        }
        while (p < s.size()) {
            unsigned char c = s[p++];
            if (c == '"') {
                return isValidUtf8(out);
            }
            if (c < 32) {
                return false;
            }
            if (c != '\\') {
                out += static_cast<char>(c);
                continue;
            }
            if (p == s.size()) {
                return false;
            }
            c = s[p++];
            switch (c) {
            case '"':
            case '\\':
            case '/':
                out += static_cast<char>(c);
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'u': {
                unsigned v, w;
                if (!hex(v)) {
                    return false;
                }
                if (v >= 0xD800 && v <= 0xDBFF) {
                    if (s.compare(p, 2, "\\u") != 0) {
                        return false;
                    }
                    p += 2;
                    if (!hex(w) || w < 0xDC00 || w > 0xDFFF) {
                        return false;
                    }
                    v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00);
                } else if (v >= 0xDC00 && v <= 0xDFFF) {
                    return false;
                }
                utf8(out, v);
                break;
            }
            default:
                return false;
            }
        }
        return false;
    }
    bool number(string& out) {
        ws();
        size_t begin = p;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9') {
            ++p;
        }
        out = s.substr(begin, p - begin);
        return !out.empty() && (out.size() == 1 || out[0] != '0');
    }
    bool object(Fields& f) {
        if (!take('{')) {
            return false;
        }
        if (take('}')) {
            return true;
        }
        do {
            string key, val;
            if (!quoted(key) || !validField(key) || f.count(key) || !take(':')) {
                return false;
            }
            if (key == "name") {
                if (!quoted(val)) {
                    return false;
                }
            } else if (key == "deadline") {
                if (!literal("null") && !quoted(val)) {
                    return false;
                }
            } else if (key == "tags" || key == "dependsOn") {
                if (!take('[')) {
                    return false;
                }
                if (!take(']')) {
                    do {
                        string item;
                        if (key == "tags") {
                            if (!quoted(item) || !isValidTitle(item)) {
                                return false;
                            }
                        } else if (!number(item) || !isValidId(item)) {
                            return false;
                        }
                        if (!val.empty()) {
                            val += '\x1f';
                        }
                        val += item;
                    } while (take(','));
                    if (!take(']')) {
                        return false;
                    }
                }
            } else if (key == "status") {
                if (literal("true")) {
                    val = "true";
                } else if (literal("false")) {
                    val = "false";
                } else {
                    return false;
                }
            } else {
                if ((key == "ownerId" || key == "teamId") && literal("null")) {
                } else if (!number(val)) {
                    return false;
                }
            }
            f[key] = val;
        } while (take(','));
        return take('}');
    }
};
// Временный массив записей: до окончания разбора основной массив не меняется.
struct ImportBatch {
    int capacity = 16;
    int count = 0;
    bool capacityExceeded = false;
    std::unique_ptr<Task[]> pending{new Task[capacity]};
    std::unique_ptr<Fields[]> records{new Fields[capacity]};

    bool append(Fields& fields) {
        if (count == MAX_TASKS) {
            capacityExceeded = true;
            return false;
        }
        if (count == capacity) {
            int grown = capacity * 2;
            if (grown > MAX_TASKS) {
                grown = MAX_TASKS;
            }
            std::unique_ptr<Task[]> newTasks(new Task[grown]);
            std::unique_ptr<Fields[]> newRecords(new Fields[grown]);
            for (int i = 0; i < count; ++i) {
                newTasks[i] = std::move(pending[i]);
                newRecords[i] = std::move(records[i]);
            }
            pending = std::move(newTasks);
            records = std::move(newRecords);
            capacity = grown;
        }
        if (!readTask(fields, pending[count])) {
            return false;
        }
        records[count++] = std::move(fields);
        return true;
    }

    HttpResponse invalid() const {
        if (capacityExceeded) {
            return makeErrorResponse(409, "Task limit reached");
        }
        HttpResponse res = makeErrorResponse(400, "Invalid import file");
        res.body = "{\"error\":\"Invalid import file\",\"record\":" + to_string(count + 1) + "}";
        return res;
    }
};

bool readCsvFile(const string& text, ImportBatch& batch) {
    size_t pos = 0;
    string header[9];
    int cols = 0;
    if (!csvRow(text, pos, header, cols)) {
        return false;
    }
    Fields headers;
    for (int i = 0; i < cols; ++i) {
        if ((!validField(header[i]) && header[i] != "tagsJson") || headers.count(header[i])) {
            return false;
        }
        headers[header[i]] = "";
    }
    if (!headers.count("name") || !headers.count("priority") ||
        (headers.count("tags") && headers.count("tagsJson"))) {
        return false;
    }
    while (pos < text.size()) {
        string cells[9];
        int n = 0;
        if (!csvRow(text, pos, cells, n) || n != cols) {
            return false;
        }
        Fields f;
        for (int i = 0; i < n; ++i) {
            f[header[i]] = cells[i];
        }
        if (f.count("tagsJson")) {
            string object = "{\"tags\":" + f["tagsJson"] + "}";
            JsonReader reader{object};
            Fields parsed;
            if (!reader.object(parsed)) {
                return false;
            }
            reader.ws();
            if (reader.p != object.size()) {
                return false;
            }
            f["tagsJson"] = parsed["tags"];
        }
        if (!batch.append(f)) {
            return false;
        }
    }
    return true;
}

bool readJsonFile(const string& text, ImportBatch& batch) {
    JsonReader reader{text};
    if (!reader.take('[')) {
        return false;
    }
    if (!reader.take(']')) {
        do {
            Fields f;
            if (!reader.object(f) || !batch.append(f)) {
                return false;
            }
        } while (reader.take(','));
        if (!reader.take(']')) {
            return false;
        }
    }
    reader.ws();
    if (reader.p != text.size()) {
        return false;
    }
    return true;
}

// Снимок перед добавлением: при ошибке возвращаем задачи, ID и теги.
struct ImportCheckpoint {
    int oldCount;
    int oldId;
    TagImportCheckpoint tags;
};

HttpResponse rollbackImport(const ImportCheckpoint& checkpoint, int record, const string& error,
                            int code = 400) {
    rollbackTagImport(checkpoint.tags);
    while (taskCount > checkpoint.oldCount) {
        taskCount--;
        tasks[taskCount] = Task{};
    }
    nextId = checkpoint.oldId;
    HttpResponse res = makeErrorResponse(code, error);
    if (record >= 0) {
        res.body =
            "{\"error\":\"" + escapeJson(error) + "\",\"record\":" + to_string(record + 1) + "}";
    }
    return res;
}

} // namespace
HttpResponse handleImportTasks(const HttpRequest& req) {
    string type = req.getHeader("Content-Type");
    type = type.substr(0, type.find(';'));
    size_t first = type.find_first_not_of(" \t");
    if (first != string::npos) {
        type = type.substr(first, type.find_last_not_of(" \t") - first + 1);
    }
    for (char& c : type) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + 32);
        }
    }
    if (type != "text/csv" && type != "application/json") {
        return makeErrorResponse(415, "Unsupported media type");
    }
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    string text = req.body;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        text.erase(0, 3);
    }
    if (!isValidUtf8(text)) {
        return makeErrorResponse(400, "Invalid import file");
    }
    ImportBatch batch;
    bool valid;
    if (type == "text/csv") {
        valid = readCsvFile(text, batch);
    } else {
        valid = readJsonFile(text, batch);
    }
    if (!valid || batch.count == 0) {
        return batch.invalid();
    }
    int count = batch.count;
    if (count > MAX_TASKS - taskCount || count > numeric_limits<int>::max() - nextId) {
        return makeErrorResponse(409, "Task limit reached");
    }
    // ID из файла используются только для разрешения ссылок внутри файла.
    map<int, int> fileIds;
    for (int i = 0; i < count; ++i) {
        string id = batch.records[i]["id"];
        if (!id.empty() && !fileIds.emplace(stoi(id), nextId + i).second) {
            HttpResponse res = makeErrorResponse(400, "Invalid import file");
            res.body = "{\"error\":\"Invalid import file\",\"record\":" + to_string(i + 1) + "}";
            return res;
        }
    }
    if (!reserveTasks(taskCount + count)) {
        return makeErrorResponse(409, "Task limit reached");
    }
    ImportCheckpoint checkpoint{taskCount, nextId, tagImportCheckpoint()};
    int oldId = checkpoint.oldId;
    // Промежуточные записи доступны только текущему запросу.
    for (int i = 0; i < count; ++i) {
        batch.pending[i].id = nextId++;
        tasks[taskCount++] = std::move(batch.pending[i]);
    }
    std::unique_ptr<ImportedDependency[]> dependencies(new ImportedDependency[10000]);
    std::unique_ptr<int[]> dependencyRecords(new int[10000]);
    int dependencyCount = 0;
#ifdef TASKMANAGER_POSTGRES
    storage::ArrayList<storage::ImportTask> records;
    records.reserve(count);
    for (int i = 0; i < count; ++i) {
        const Task& task = tasks[checkpoint.oldCount + i];
        storage::ImportTask item;
        item.sourceId = oldId + i; item.name = task.name; item.priority = task.priority;
        item.status = task.status; item.deadline = task.deadline.value_or("");
        records.push_back(item);
    }
#endif
    for (int i = 0; i < count; ++i) {
        for (const string field : {"tags", "dependsOn"}) {
            bool jsonTags = field == "tags" && batch.records[i].count("tagsJson");
            const string& list = batch.records[i][jsonTags ? "tagsJson" : field];
            const char separator = type == "text/csv" && !jsonTags ? ';' : '\x1f';
            if (list.empty()) {
                continue;
            }
            size_t start = 0;
            while (true) {
                size_t end = list.find(separator, start);
                string item = list.substr(start, end == string::npos ? end : end - start);
                if (field == "tags") {
                    if (!isValidTitle(item)) {
                        return rollbackImport(checkpoint, i, "Invalid import file");
                    }
#ifdef TASKMANAGER_POSTGRES
                    records[i].tags.push_back(item);
#endif
                    if (!importTaskTag(oldId + i, item)) {
                        return rollbackImport(checkpoint, i, "Tag limit reached", 409);
                    }
                } else {
                    if (!isValidId(item) || !fileIds.count(stoi(item))) {
                        return rollbackImport(checkpoint, i, "Invalid import file");
                    }
                    if (dependencyCount == 10000) {
                        return rollbackImport(checkpoint, i, "Dependency limit reached", 409);
                    }
#ifdef TASKMANAGER_POSTGRES
                    records[i].dependsOnIds.push_back(fileIds.at(stoi(item)));
#endif
                    dependencies[dependencyCount] = {oldId + i, fileIds.at(stoi(item))};
                    dependencyRecords[dependencyCount++] = i;
                }
                if (end == string::npos) {
                    break;
                }
                start = end + 1;
            }
        }
    }
    int badIndex = -1;
    string error = importDependencies(dependencies.get(), dependencyCount, badIndex);
    if (!error.empty()) {
        return rollbackImport(checkpoint, badIndex < 0 ? -1 : dependencyRecords[badIndex], error,
                              409);
    }
#ifdef TASKMANAGER_POSTGRES
    auto result = storage::importTasks(database::connection(), database::scope(), records);
    if (!result.success) return rollbackImport(checkpoint, result.record - 1, result.message, 409);
#endif
    HttpResponse res;
    res.statusCode = 201;
    res.contentType = "application/json";
    res.body = "{\"imported\":" + to_string(count) + "}";
    return res;
}
