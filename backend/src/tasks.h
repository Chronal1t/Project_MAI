#pragma once
#include "models.h"
using namespace std;

Task* findTaskById(int id);
bool deleteTaskById(int id);
string getTaskJson(const Task& task);
string getTasksJson(const Task arr[], int count);
int filterTasks(const Task arr[], int count, optional<bool> status, int priority,
                Task result[], const string& query = "");
