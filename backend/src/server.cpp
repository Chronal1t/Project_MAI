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
    if (serverSocket == INVALID_SOCKET)  {
        WSACleanup();
        return false;
    }
    
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port);
    
    if (bind(serverSocket, (sockaddr*)&serverAddr,
        sizeof(serverAddr)) == SOCKET_ERROR) {
        stop();
        return false;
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
    SOCKET clientSocket = accept(serverSocket, nullptr, nullptr);

    if (clientSocket == INVALID_SOCKET) return INVALID_SOCKET;

    DWORD timeout = 5000;

    if (setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO,
        reinterpret_cast<const char*>(&timeout),
        sizeof(timeout)) == SOCKET_ERROR
        || setsockopt(clientSocket, SOL_SOCKET, SO_SNDTIMEO,
        reinterpret_cast<const char*>(&timeout),
        sizeof(timeout)) == SOCKET_ERROR) {

        closesocket(clientSocket);
        return INVALID_SOCKET;
    }

    return clientSocket;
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

    // Разбираем полученные заголовки
    HttpRequest req = parseHttpRequest(raw.substr(0, bodyStart));

    if (req.method.empty()) {
        return HttpRequest();
    }

    // Пока не поддерживаем Transfer-Encoding
    if (req.headers.find("transfer-encoding") != req.headers.end()) {
        return HttpRequest();
    }

    // Определяем размер тела
    const size_t MAX_BODY_SIZE = 10 * 1024 * 1024;
    size_t contentLength = 0;

    auto it = req.headers.find("content-length");

    if (it != req.headers.end()) {
        string value = it->second;

        if (value.empty() ||
            value.find_first_not_of("0123456789") != string::npos) {
            return HttpRequest();
        }

        try {
            unsigned long long length = stoull(value);

            if (length > MAX_BODY_SIZE) {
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
    req.body = raw.substr(bodyStart, contentLength);

    return req;
}

// Метод sendResponse
void SocketServer::sendResponse(SOCKET clientSocket, const HttpResponse& res) {
    string response = res.toString();
    size_t totalSent = 0;
    int bytesSend = 0;
    const int CHUNK_SIZE = 8192;

    while(totalSent < response.length()) {
        size_t remaining = response.size() - totalSent;

        if  (remaining > CHUNK_SIZE) bytesSend = CHUNK_SIZE;
        else bytesSend = remaining;

        bytesSend = send(clientSocket, response.c_str() + totalSent, bytesSend, 0);

        if (bytesSend <= 0) break;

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
    WSACleanup();
}