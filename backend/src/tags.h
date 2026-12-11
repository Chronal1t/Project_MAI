#pragma once
#include "http.h"

struct TagImportCheckpoint { int tagCount, linkCount, nextTagId; };
TagImportCheckpoint tagImportCheckpoint();
void rollbackTagImport(TagImportCheckpoint checkpoint);
bool importTaskTag(int taskId, const string& name);

bool tagExists(int tagId);
bool taskHasTag(int taskId, int tagId);
void removeTaskTags(int taskId);
HttpResponse handleTags(const HttpRequest& req);
HttpResponse handleTaskTags(const HttpRequest& req);
