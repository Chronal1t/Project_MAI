#include "server.h"
#include <iostream>
#include <chrono>

using namespace std;

static bool setTimeout(SOCKET client, int option, long milliseconds) {
#ifdef _WIN32
    DWORD timeout = static_cast<DWORD>(milliseconds);
#else
    timeval timeout{milliseconds / 1000, (milliseconds % 1000) * 1000};
#endif
    return setsockopt(client, SOL_SOCKET, option, reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != SOCKET_ERROR;
}

// Конструктор
SocketServer::SocketServer(int p) {
    port = p;
    serverSocket = INVALID_SOCKET;
}

SocketServer::~SocketServer() {
    stop();
}

// Метод start
bool SocketServer::start() {
    if (initialized) {
        return false;
    }
    if (port < 0 || port > 65535) {
        return false;
    }
    #ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return false;
    }
    #endif
    initialized = true;

    serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == INVALID_SOCKET) {
        stop();
        return false;
    }

#ifndef _WIN32
    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    serverAddr.sin_port = htons(static_cast<unsigned short>(port));

    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        stop();
        return false;
    }
    if (port == 0) {
#ifdef _WIN32
        int length = sizeof(serverAddr);
#else
        socklen_t length = sizeof(serverAddr);
#endif
        if (getsockname(serverSocket, reinterpret_cast<sockaddr*>(&serverAddr), &length) == SOCKET_ERROR) {
            stop(); return false;
        }
        port = ntohs(serverAddr.sin_port);
    }
    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        stop();
        return false;
    }

    cout << "Server started on http://localhost:" << port << endl;
    return true;
}

// Метод acceptClient
SOCKET SocketServer::acceptClient() {
    if (serverSocket == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }
    // Периодически возвращаем управление main(), чтобы Ctrl+C мог завершить цикл.
    fd_set readSet;
    FD_ZERO(&readSet);
#ifndef _WIN32
    if (serverSocket >= FD_SETSIZE) return INVALID_SOCKET;
#endif
    FD_SET(serverSocket, &readSet);
    timeval wait{0, 250000};
#ifdef _WIN32
    int descriptors = 0;
#else
    int descriptors = serverSocket + 1;
#endif
    if (select(descriptors, &readSet, nullptr, nullptr, &wait) <= 0) {
        return INVALID_SOCKET;
    }
    SOCKET clientSocket = accept(serverSocket, nullptr, nullptr);

    if (clientSocket == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    if (!setTimeout(clientSocket, SO_RCVTIMEO, 5000) || !setTimeout(clientSocket, SO_SNDTIMEO, 5000)) {
        closesocket(clientSocket);
        return INVALID_SOCKET;
    }

    return clientSocket;
}

static HttpRequest requestError(int status) {
    HttpRequest req;
    req.errorStatus = status;
    return req;
}

// Ограничение ожидания всего запроса, а не только отдельного recv().
static int receiveBefore(SOCKET client, char* buffer, int size,
                         chrono::steady_clock::time_point deadline) {
    auto remaining =
        chrono::duration_cast<chrono::milliseconds>(deadline - chrono::steady_clock::now()).count();
    if (remaining <= 0) {
        return SOCKET_ERROR;
    }
    if (!setTimeout(client, SO_RCVTIMEO, static_cast<long>(remaining))) {
        return SOCKET_ERROR;
    }
    return recv(client, buffer, size, 0);
}

HttpRequest SocketServer::receiveRequest(SOCKET clientSocket) {
    char buffer[8192];
    string raw;
    const size_t MAX_HEADER_SIZE = 16 * 1024;
    auto deadline = chrono::steady_clock::now() + chrono::seconds(5);

    while (raw.find("\r\n\r\n") == string::npos) {
        int bytesRead = receiveBefore(clientSocket, buffer, sizeof(buffer), deadline);
        if (bytesRead <= 0) {
            return HttpRequest();
        }
        raw.append(buffer, bytesRead);
        if (raw.size() > MAX_HEADER_SIZE + 3 && raw.find("\r\n\r\n") == string::npos) {
            return requestError(431);
        }
    }
    size_t headerEnd = raw.find("\r\n\r\n");
    size_t bodyStart = headerEnd + 4;
    if (headerEnd > MAX_HEADER_SIZE) {
        return requestError(431);
    }

    HttpRequest req = parseHttpRequest(raw.substr(0, bodyStart));
    if (req.method.empty()) {
        return requestError(400);
    }
    size_t contentLength = 0;
    int error = getContentLength(req, contentLength);
    if (error != 0) {
        return requestError(error);
    }

    while (raw.size() - bodyStart < contentLength) {
        int bytesRead = receiveBefore(clientSocket, buffer, sizeof(buffer), deadline);
        if (bytesRead <= 0) {
            return HttpRequest();
        }
        raw.append(buffer, bytesRead);
    }
    req.body = raw.substr(bodyStart, contentLength);
    return req;
}

// Метод sendResponse
void SocketServer::sendResponse(SOCKET clientSocket, const HttpResponse& res) {
    string response = res.toString();
    size_t totalSent = 0;
    int bytesSend = 0;
    const size_t CHUNK_SIZE = 8192;
    auto deadline = chrono::steady_clock::now() + chrono::seconds(5);

    while (totalSent < response.length()) {
        auto timeLeft =
            chrono::duration_cast<chrono::milliseconds>(deadline - chrono::steady_clock::now())
                .count();
        if (timeLeft <= 0) {
            break;
        }
        if (!setTimeout(clientSocket, SO_SNDTIMEO, static_cast<long>(timeLeft))) {
            break;
        }

        size_t remaining = response.size() - totalSent;

        bytesSend = static_cast<int>(remaining > CHUNK_SIZE ? CHUNK_SIZE : remaining);

#ifdef _WIN32
        bytesSend = send(clientSocket, response.c_str() + totalSent, bytesSend, 0);
#else
        bytesSend = send(clientSocket, response.c_str() + totalSent, bytesSend, MSG_NOSIGNAL);
#endif

        if (bytesSend <= 0) {
            break;
        }

        totalSent += bytesSend;
    }

    closesocket(clientSocket);
}

// Метод stop
void SocketServer::stop() {
    if (serverSocket != INVALID_SOCKET) {
        closesocket(serverSocket);
        serverSocket = INVALID_SOCKET;
    }
    if (initialized) {
#ifdef _WIN32
        WSACleanup();
#endif
        initialized = false;
    }
}
