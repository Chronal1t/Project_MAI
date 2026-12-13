#pragma once
#include "server.h"
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <memory>

class ThreadPool {
    static constexpr int MAX_PENDING = 64;
    std::queue<SOCKET> clients;
    std::mutex mutex;
    std::condition_variable ready;
    std::unique_ptr<std::thread[]> workers;
    int count;
    bool stopping = false;
    std::function<void(SOCKET)> process;
    void worker();
public:
    ThreadPool(int count, std::function<void(SOCKET)> handler);
    ~ThreadPool();
    bool submit(SOCKET client);
    void stop();
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
};
