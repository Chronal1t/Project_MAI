#include "routes.h"
#include "controllers.h"
#include "importer.h"
#include "graph.h"
#include "tags.h"
#include "exporter.h"

void registerRoutes(Router& router) {
    router.add("GET", "/", handleGetRoot);
    router.add("GET", "/style.css", handleGetCss);
    router.add("GET", "/api/tasks", handleGetTasks);
    router.add("GET", "/api/tasks/stats", handleGetTaskStats);
    router.add("POST", "/api/tasks", handlePostTasks);
    router.add("POST", "/api/tasks/import", handleImportTasks);
    router.add("GET", "/api/tasks/export", handleExportTasks);
    router.add("GET", "/api/dependencies", handleDependencies);
    router.add("POST", "/api/dependencies", handleDependencies);
    router.add("DELETE", "/api/dependencies", handleDependencies);
    router.add("GET", "/api/tasks/recommendations", handleRecommendations);
    router.add("GET", "/api/graph", handleGraph);
    router.add("GET", "/api/tags", handleTags);
    router.add("POST", "/api/tags", handleTags);
    router.add("DELETE", "/api/tags", handleTags);
    router.add("GET", "/api/task-tags", handleTaskTags);
    router.add("POST", "/api/task-tags", handleTaskTags);
    router.add("DELETE", "/api/task-tags", handleTaskTags);
    router.addPrefix("GET", "/api/tasks/", handleGetTask);
    router.addPrefix("PUT", "/api/tasks/", handlePutTask);
    router.addPrefix("PATCH", "/api/tasks/", handlePatchTaskStatus);
    router.addPrefix("DELETE", "/api/tasks/", handleDeleteTask);
}
