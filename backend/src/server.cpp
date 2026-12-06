#include "server.h"
#include <iostream>

using namespace std;

// Конструктор
SocketServer::SocketServer(int p) {
    port = p;
    serverSocket = INVALID_SOCKET;
}

// Метод start (должен возвращать bool)
bool SocketServer::start() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) return false;
    
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == INVALID_SOCKET) return false;
    
    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port);
    
    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) return false;
    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) return false;
    
    cout << "Server started on http://localhost:" << port << endl;
    return true;
}

// Метод acceptClient
SOCKET SocketServer::acceptClient() {
    return accept(serverSocket, nullptr, nullptr);
}

// Метод receiveRequest (должен возвращать HttpRequest)
HttpRequest SocketServer::receiveRequest(SOCKET clientSocket) {
    char buffer[8192];
    string raw;
    const size_t MAX_HEADER_SIZE = 16 * 1024;

    while (raw.find("\r\n\r\n") == string::npos) {
        int bytesRead = recv(clientSocket, buffer, sizeof(buffer), 0);

        if (bytesRead <= 0) {
            return HttpRequest();
        }
        raw.append(buffer, bytesRead);
        if (raw.size() > MAX_HEADER_SIZE &&
            raw.find("\r\n\r\n") == string::npos) {
            return HttpRequest();
        }
    }
    size_t headerEnd = raw.find("\r\n\r\n");
    size_t bodyStart = headerEnd + 4;

    if (headerEnd > MAX_HEADER_SIZE) {
        return HttpRequest();
    }

    string headers = raw.substr(0, headerEnd);
    size_t contentLength = 0;

    size_t lengthPos = headers.find("\r\nContent-Length:");

    if (lengthPos != string::npos) {
        size_t valueStart = lengthPos + 17;
        size_t valueEnd = headers.find("\r\n", valueStart);

        string value = headers.substr(
            valueStart,
            valueEnd == string::npos
                ? string::npos
                : valueEnd - valueStart
        );

        try {
            size_t parsed = 0;
            unsigned long long length = stoull(value, &parsed);

            if (parsed != value.size() || length > 10 * 1024 * 1024) {
                return HttpRequest();
            }

            contentLength = static_cast<size_t>(length);
        }
        catch (...) {
            return HttpRequest();
        }
    }
    while (raw.size() - bodyStart < contentLength) {
        int bytesRead = recv(clientSocket, buffer, sizeof(buffer), 0);

        if (bytesRead <= 0) {
            return HttpRequest();
        }

        raw.append(buffer, bytesRead);
    }
    raw.resize(bodyStart + contentLength);

    return parseHttpRequest(raw);
}

// Метод sendResponse
void SocketServer::sendResponse(SOCKET clientSocket, const HttpResponse& res) {
    string response = res.toString();
    send(clientSocket, response.c_str(), response.length(), 0);
    closesocket(clientSocket);
}

// Метод stop
void SocketServer::stop() {
    if (serverSocket != INVALID_SOCKET) {
        closesocket(serverSocket);
    }
    WSACleanup();
}