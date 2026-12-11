#pragma once
#include "http.h"

HttpResponse handleGetRoot(const HttpRequest& req);
HttpResponse handleGetCss(const HttpRequest& req);
HttpResponse handleGetTasks(const HttpRequest& req);
HttpResponse handleGetTaskStats(const HttpRequest& req);
HttpResponse handlePostTasks(const HttpRequest& req);
HttpResponse handleGetTask(const HttpRequest& req);
HttpResponse handlePutTask(const HttpRequest& req);
HttpResponse handlePatchTaskStatus(const HttpRequest& req);
HttpResponse handleDeleteTask(const HttpRequest& req);
