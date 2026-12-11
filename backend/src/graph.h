#pragma once
#include "http.h"
struct ImportedDependency { int taskId, dependsOnId; };
// Проверяем весь пакет связей до изменения графа.
string importDependencies(const ImportedDependency dependencies[], int count, int& badIndex);
void removeTaskDependencies(int id);
bool canCompleteTask(int id);
bool canReopenTask(int id);
HttpResponse handleDependencies(const HttpRequest& req);
HttpResponse handleRecommendations(const HttpRequest& req);
HttpResponse handleGraph(const HttpRequest& req);
