#pragma once
#include "http.h"
#include <array>
#include <chrono>
#include <map>
#include <mutex>
#include <string>

namespace auth_internal {
using Clock = std::chrono::steady_clock;
using Bytes = std::array<unsigned char, 32>;

struct User {
    int id;
    std::string name;
    Bytes salt;
    Bytes hash;
    int failures = 0;
    Clock::time_point lockedUntil{};
    int teamId = 0;
};

// Оперативное хранилище пользователей используется только модульными тестами без БД.
extern std::map<std::string, User> users;
extern std::mutex sessionMutex;
User* userById(int id);

bool randomBytes(Bytes& bytes);
bool derive(const std::string& password, const Bytes& salt, Bytes& hash);
bool equal(const Bytes& a, const Bytes& b);
std::string tokenString(const Bytes& data);

HttpResponse json(const std::string& body, int status = 200);
std::string userJson(int id, const std::string& name);

void purgeExpired();
User* sessionUser(const HttpRequest& req);
HttpResponse authRoute(const HttpRequest& req);

// Ключ > 0 — личная область; ключ < 0 — командная область.
// Деструктор восстанавливает прежнее состояние при любом выходе из запроса.
class WorkspaceGuard {
private:
    int id;
    bool task = false;
    bool tag = false;
    bool graph = false;
    void restore();

public:
    explicit WorkspaceGuard(int owner);
    ~WorkspaceGuard();
    WorkspaceGuard(const WorkspaceGuard&) = delete;
    WorkspaceGuard& operator=(const WorkspaceGuard&) = delete;
};

bool teamExists(int id);
HttpResponse teamRoute(User& user, const HttpRequest& req);
HttpResponse assignTask(const User& user, const HttpRequest& req);
} // namespace auth_internal
