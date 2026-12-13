#pragma once
#include "http.h"

struct TagImportCheckpoint {
    int tagCount, linkCount, nextTagId;
};
TagImportCheckpoint tagImportCheckpoint();
void rollbackTagImport(TagImportCheckpoint checkpoint);
bool importTaskTag(int taskId, const std::string& name);

bool tagExists(int tagId);
bool taskHasTag(int taskId, int tagId);
void removeTaskTags(int taskId);
HttpResponse handleTags(const HttpRequest& req);
HttpResponse handleTaskTags(const HttpRequest& req);

void swapTagWorkspace(int id);
void discardTagWorkspace(int id);
std::string exportTaskTags(int taskId);

#ifdef TASKMANAGER_POSTGRES
void loadDatabaseTags();
#endif
