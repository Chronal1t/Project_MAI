#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <unistd.h>
using SOCKET = int;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
inline int closesocket(SOCKET fd) { return close(fd); }
#endif
#include "http.h"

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
    int getPort() const { return port; }
    void stop();

    SOCKET acceptClient();
    HttpRequest receiveRequest(SOCKET clientSocket);
    void sendResponse(SOCKET clientSocket, const HttpResponse& res);
};
