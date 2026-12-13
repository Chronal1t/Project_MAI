#pragma once
#include "http.h"
struct ImportedDependency {
    int taskId, dependsOnId;
};
// Проверяем весь пакет связей до изменения графа.
std::string importDependencies(const ImportedDependency dependencies[], int count, int& badIndex);
void removeTaskDependencies(int id);
bool canCompleteTask(int id);
bool canReopenTask(int id);
HttpResponse handleDependencies(const HttpRequest& req);
HttpResponse handleRecommendations(const HttpRequest& req);
HttpResponse handleGraph(const HttpRequest& req);
void swapGraphWorkspace(int id);
void discardGraphWorkspace(int id);
std::string exportTaskDependencies(int id, bool jsonFormat);

#ifdef TASKMANAGER_POSTGRES
void loadDatabaseDependencies();
#endif
