#pragma once
#include "models.h"

std::string lowerName(std::string text);
std::string escapeJson(const std::string& str);
Task* findTaskById(int id);
bool deleteTaskById(int id);
std::string getTaskJson(const Task& task);
std::string getTasksJson(const Task arr[], int count);
int filterTasks(const Task arr[], int count, std::optional<bool> status, int priority,
                Task result[], const std::string& query = "", const std::string& deadline = "",
                const std::string& deadlineFrom = "", const std::string& deadlineTo = "");
std::string getTaskStatsJson(const Task arr[], int count);
