#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <csignal>
#endif
#include <iostream>
#include <atomic>
#include "tasks.h"
#include "server.h"
#include "router.h"
#include "routes.h"
#include "controllers.h"
#include "importer.h"
#include "graph.h"
#include "tags.h"
#include "auth.h"
#include "exporter.h"
#include "database.h"
#include "thread_pool.h"
#include <mutex>

using namespace std;

// Обработчик Ctrl+C только выставляет флаг; ресурсы закрывает основной поток.
#ifdef _WIN32
static atomic<bool> stopRequested{false};
static BOOL WINAPI onConsoleControl(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        stopRequested.store(true);
        return TRUE;
    }
    return FALSE;
}

#else
static volatile std::sig_atomic_t signalStop = 0;
static void onSignal(int) { signalStop = 1; }
#endif

static bool stopping() {
#ifdef _WIN32
    return stopRequested.load();
#else
    return signalStop != 0;
#endif
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    if (!SetConsoleCtrlHandler(onConsoleControl, TRUE)) {
        cerr << "Cannot install console handler" << endl;
        return 1;
    }

#else
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
#endif
    try { database::checkDatabase(); }
    catch (const std::exception& error) {
        cerr << "PostgreSQL startup failed: " << error.what() << endl;
        return 1;
    }
    SocketServer server(8080);
    if (!server.start()) {
        return 1;
    }

    Router router;
    registerRoutes(router);

    mutex logMutex;
    try {
        ThreadPool pool(4, [&](SOCKET client) {
            HttpRequest req = server.receiveRequest(client);

            if (req.errorStatus != 0) {
                string message = "Bad request";
                if (req.errorStatus == 413) {
                    message = "Request body too large";
                }
                if (req.errorStatus == 431) {
                    message = "Request headers too large";
                }
                if (req.errorStatus == 417) {
                    message = "Unsupported expectation";
                }
                server.sendResponse(client, makeErrorResponse(req.errorStatus, message));
                return;
            }

            if (req.method.empty()) {
                closesocket(client);
                return;
            }
            {
                lock_guard<mutex> lock(logMutex);
                cout << "[" << req.method << "] " << req.path << endl;
            }
            HttpResponse res = dispatchAuthenticated(router, req);

            server.sendResponse(client, res);
        });
        cout << "PostgreSQL connected; 4 worker threads" << endl;
        while (!stopping()) {
            SOCKET client = server.acceptClient();
            if (client == INVALID_SOCKET) continue;
            if (!pool.submit(client)) closesocket(client);
        }
        pool.stop();
    } catch (const std::exception& error) {
        cerr << "Server error: " << error.what() << endl;
        return 1;
    }
    server.stop();
#ifdef _WIN32
    SetConsoleCtrlHandler(onConsoleControl, FALSE);
#endif
    return 0;
}
