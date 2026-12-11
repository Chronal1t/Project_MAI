#pragma once
#include "models.h"
using namespace std;

string lowerName(string text);
string escapeJson(const string& str);
Task* findTaskById(int id);
bool deleteTaskById(int id);
string getTaskJson(const Task& task);
string getTasksJson(const Task arr[], int count);
int filterTasks(const Task arr[], int count, optional<bool> status, int priority,
                Task result[], const string& query = "",
                const string& deadline = "", const string& deadlineFrom = "",
                const string& deadlineTo = "");
string getTaskStatsJson(const Task arr[], int count);
