#pragma once
#include <string>
#include <optional>

// Поля и типы совпадают со storage::StoredTask.
struct Task {
    int id;
    std::optional<int> ownerId;
    std::optional<int> teamId;
    std::string name;
    int priority;
    bool status;
    std::optional<std::string> deadline;
};

constexpr int MAX_TASKS = 1000;
extern Task tasks[MAX_TASKS];
extern int taskCount;
extern int nextId;
