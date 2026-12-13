#pragma once
#include <string>
#include <optional>

// Модель приложения; записи PostgreSQL преобразуются из StoredTask.
struct Task {
    int id;
    std::optional<int> ownerId;
    std::optional<int> teamId;
    std::string name;
    int priority;
    bool status;
    std::optional<std::string> deadline;
};

// Защитный предел на пользователя, память выделяется по мере роста.
constexpr int MAX_TASKS = 50000;
extern thread_local Task* tasks;
bool reserveTasks(int required);
int currentOwnerId();
std::optional<int> currentTeamId();
void discardTaskWorkspace(int id);
void swapTaskWorkspace(int ownerId);
extern thread_local int taskCount;
extern thread_local int nextId;
