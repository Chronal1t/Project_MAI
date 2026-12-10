#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "http.h"

using namespace std;

class SocketServer {
private:
    SOCKET serverSocket;
    int port;
    bool initialized = false;

public:
    SocketServer(int port);
    ~SocketServer();
    SocketServer(const SocketServer&) = delete;
    SocketServer& operator=(const SocketServer&) = delete;
    bool start();
    void stop();
    
    SOCKET acceptClient();
    HttpRequest receiveRequest(SOCKET clientSocket);
    void sendResponse(SOCKET clientSocket, const HttpResponse& res);
};
