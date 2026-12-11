#pragma once
#include "models.h"

void sortTaskArray(Task* arr, int count, const std::string& field, const std::string& algorithm,
                   bool ascending);
int binaryNameSearch(Task* arr, int count, const std::string& name);
int topTasks(Task* arr, int count, int n, bool useTree);
