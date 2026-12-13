#include "thread_pool.h"
#include <stdexcept>

ThreadPool::ThreadPool(int size, std::function<void(SOCKET)> handler)
    : count(size), process(std::move(handler)) {
    if (count < 1 || count > 32) throw std::invalid_argument("Invalid worker count");
    workers.reset(new std::thread[count]);
    try {
        for (int i = 0; i < count; ++i) workers[i] = std::thread(&ThreadPool::worker, this);
    } catch (...) {
        stop();
        throw;
    }
}
ThreadPool::~ThreadPool() { stop(); }

bool ThreadPool::submit(SOCKET client) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (stopping || clients.size() >= MAX_PENDING) return false;
        clients.push(client);
    }
    ready.notify_one();
    return true;
}

void ThreadPool::worker() {
    while (true) {
        SOCKET client;
        {
            std::unique_lock<std::mutex> lock(mutex);
            ready.wait(lock, [this] { return stopping || !clients.empty(); });
            if (stopping && clients.empty()) return;
            client = clients.front();
            clients.pop();
        }
        // Сетевой ввод, обработка и отправка ответа выполняются в рабочем потоке.
        try { process(client); }
        catch (...) { closesocket(client); }
    }
}
void ThreadPool::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
        while (!clients.empty()) {
            closesocket(clients.front());
            clients.pop();
        }
    }
    ready.notify_all();
    for (int i = 0; i < count; ++i) {
        if (workers[i].joinable()) workers[i].join();
    }
}
