#include <iostream>
#include <atomic>
#include "tasks.h"
#include "server.h"
#include <windows.h>
#include "router.h"
#include "controllers.h"
#include "importer.h"
#include "graph.h"
#include "tags.h"

using namespace std;

static atomic<bool> stopRequested{false};

// Обработчик Ctrl+C только выставляет флаг; ресурсы закрывает основной поток.
static BOOL WINAPI onConsoleControl(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        stopRequested.store(true);
        return TRUE;
    }
    return FALSE;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    if (!SetConsoleCtrlHandler(onConsoleControl, TRUE)) {
        cerr << "Cannot install console handler" << endl;
        return 1;
    }

    // Инициализация данных
    tasks[0] = {nextId++, 1, nullopt, "Купить молоко", 1, false, string("2026-11-10")};
    tasks[1] = {nextId++, 1, nullopt, "Выучить сокеты", 5, false, string("2026-11-15")};
    taskCount = 2;

    SocketServer server(8080);
    if (!server.start()) {
        return 1;
    }

    Router router;
    router.add("GET", "/", handleGetRoot);
    router.add("GET", "/style.css", handleGetCss);
    router.add("GET", "/api/tasks", handleGetTasks);
    router.add("GET", "/api/tasks/stats", handleGetTaskStats);
    router.add("POST", "/api/tasks", handlePostTasks);
    router.add("POST", "/api/tasks/import", handleImportTasks);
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

    while (!stopRequested.load()) {
        SOCKET client = server.acceptClient();
        if (client == INVALID_SOCKET) continue;

        HttpRequest req = server.receiveRequest(client);

        if (req.errorStatus != 0) {
            string message = "Bad request";
            if (req.errorStatus == 413) message = "Request body too large";
            if (req.errorStatus == 431) message = "Request headers too large";
            if (req.errorStatus == 417) message = "Unsupported expectation";
            server.sendResponse(client, makeErrorResponse(req.errorStatus, message));
            continue;
        }

        if (req.method.empty()) {
            closesocket(client);
            continue;
        }
        cout << "[" << req.method << "] " << req.path << endl;
        HttpResponse res = router.dispatch(req);

        server.sendResponse(client, res);
    }

    server.stop();
    SetConsoleCtrlHandler(onConsoleControl, FALSE);
    return 0;
}
