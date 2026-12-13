#include "thread_pool.h"
#include "models.h"
#include "storage/array_list.h"
#include <atomic>
#include <iostream>
#include <chrono>

// Сокеты и WinSock проверяем на реальном loopback, а не на имитации HTTP.
static SOCKET connectClient(int port) {
    SOCKET client = socket(AF_INET, SOCK_STREAM, 0);
    if (client == INVALID_SOCKET) return client;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<unsigned short>(port));
#ifdef _WIN32
    DWORD timeout = 2000;
#else
    timeval timeout{2, 0};
#endif
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    if (connect(client, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
        closesocket(client); return INVALID_SOCKET;
    }
    return client;
}
int main() {
    storage::ArrayList<std::string> values;
    for (int i = 0; i < 2048; ++i) values.push_back(std::to_string(i));
    storage::ArrayList<std::string> copy = values;
    storage::ArrayList<std::string> moved = std::move(copy);
    copy.push_back("again");
    if (moved.size() != 2048 || copy.size() != 1 || moved[2047] != "2047") return 1;
    std::cout << "Storage dynamic array: PASS\n";
    SocketServer server(0);
    if (!server.start()) return 1;
    std::atomic<int> reading{0}, finished{0}, overlap{0}, wrong{0};
    ThreadPool pool(4, [&](SOCKET client) {
        // У каждого рабочего потока собственное состояние.
        taskCount = static_cast<int>(client);
        if (++reading > 1) overlap++;
        HttpRequest req = server.receiveRequest(client);
        if (taskCount != static_cast<int>(client)) wrong++;
        --reading;
        if (!req.method.empty()) {
            HttpResponse res; res.body = "worker-ok";
            server.sendResponse(client, res);
        } else {
            closesocket(client);
        }
        ++finished;
    });
    SOCKET slow = connectClient(server.getPort());
    if (slow == INVALID_SOCKET) return 1;
    SOCKET accepted = server.acceptClient();
    if (accepted == INVALID_SOCKET || !pool.submit(accepted)) { closesocket(slow); return 1; }
    for (int i = 0; i < 100 && reading == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    SOCKET fast = connectClient(server.getPort());
    if (fast == INVALID_SOCKET) { closesocket(slow); return 1; }
    accepted = server.acceptClient();
    if (accepted == INVALID_SOCKET || !pool.submit(accepted)) { closesocket(slow); closesocket(fast); return 1; }
    const std::string request = "GET / HTTP/1.1\r\nHost: localhost\r\n\r\n";
    send(fast, request.c_str(), static_cast<int>(request.size()), 0);
    char buffer[1024]; std::string response;
    int n;
    while ((n = recv(fast, buffer, sizeof(buffer), 0)) > 0) response.append(buffer, n);
    // Второй клиент уже получил ответ, хотя первый не прислал запрос.
    bool fastCompleted = response.find("worker-ok") != std::string::npos && n == 0 && reading == 1;
    closesocket(fast); closesocket(slow);
    pool.stop();
    server.stop();
    if (!fastCompleted || !overlap || wrong || taskCount != 0 || finished != 2) return 1;
    std::cout << "Concurrent HTTP, slow client isolation and thread-local state: PASS\n";
}
