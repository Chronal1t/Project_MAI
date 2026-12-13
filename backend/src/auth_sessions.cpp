#include "database.h"
#include "auth_internal.h"
#include "tasks.h"

using namespace std;

namespace auth_internal {
struct Session {
    int userId;
    string username;
    Clock::time_point expires;
};
static map<string, Session> sessions;
#ifndef TASKMANAGER_POSTGRES
constexpr int MAX_USERS = 100;
#else
struct LoginAttempts { int failures = 0; Clock::time_point lockedUntil{}; };
static map<int, LoginAttempts> attempts;
static bool readHex(const string& text, Bytes& bytes) {
    if (text.size() != 64 || text.find_first_not_of("0123456789abcdef") != string::npos) return false;
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<unsigned char>(stoi(text.substr(i * 2, 2), nullptr, 16));
    return true;
}
#endif

static string sessionToken(const HttpRequest& req) {
    string cookie = req.getHeader("Cookie"), token;
    size_t pos = 0;
    while (pos < cookie.size()) {
        size_t end = cookie.find(';', pos);
        string item = cookie.substr(pos, end == string::npos ? end : end - pos);
        size_t first = item.find_first_not_of(" \t");
        if (first != string::npos) {
            item.erase(0, first);
        }
        if (item.compare(0, 11, "tm_session=") == 0) {
            if (!token.empty()) {
                return "";
            }
            token = item.substr(11);
            if (token.size() != 64 || token.find_first_not_of("0123456789abcdef") != string::npos) {
                return "";
            }
        }
        if (end == string::npos) {
            break;
        }
        pos = end + 1;
    }
    return token;
}
void purgeExpired() {
    auto now = Clock::now();
    for (auto it = sessions.begin(); it != sessions.end();) {
        if (it->second.expires <= now) {
            it = sessions.erase(it);
        } else {
            ++it;
        }
    }
}
User* sessionUser(const HttpRequest& req) {
    auto session = sessions.find(sessionToken(req));
    if (session == sessions.end()) {
        return nullptr;
    }
    return userById(session->second.userId);
}

static HttpResponse issueSession(const User& user, const HttpRequest& req, int status) {
    Bytes random{};
    string token;
    do {
        if (!randomBytes(random)) {
            return makeErrorResponse(500, "Random generator failed");
        }
        token = tokenString(random);
    } while (sessions.count(token));
    // Одна активная сессия на пользователя. Новый вход отзывает старую.
    for (auto it = sessions.begin(); it != sessions.end();) {
        if (it->second.userId == user.id) {
            it = sessions.erase(it);
        } else {
            ++it;
        }
    }
    sessions.erase(sessionToken(req));
    sessions.emplace(token, Session{user.id, user.name, Clock::now() + std::chrono::hours(8)});
    HttpResponse res = json(userJson(user.id, user.name), status);
    res.headers["Set-Cookie"] =
        "tm_session=" + token + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=28800";
    return res;
}
static bool credentials(const HttpRequest& req, string& username, string& password) {
    map<string, string> params;
    if (!parseParams(req.body, params) || params.size() != 2 || !params.count("username") ||
        !params.count("password")) {
        return false;
    }
    username = lowerName(params.at("username"));
    password = params.at("password");
    if (username.size() < 3 || username.size() > 32 ||
        username.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != string::npos) {
        return false;
    }
    if (password.size() < 12 || password.size() > 128) {
        return false;
    }
    return true;
}
// Регистрация: создаём пользователя, затем выдаём сессию.
static HttpResponse registerUser(const HttpRequest& req, const string& username,
                                 const string& password) {
#ifdef TASKMANAGER_POSTGRES
    User user{}; user.name = username;
    if (!randomBytes(user.salt) || !derive(password, user.salt, user.hash)) return makeErrorResponse(500, "Password hashing failed");
    auto id = storage::createUser(database::connection(), username, tokenString(user.hash), tokenString(user.salt));
    if (!id) return makeErrorResponse(409, "Username exists");
    user.id = *id;
    return issueSession(user, req, 201);
#else
    auto it = users.find(username);
    if (it != users.end()) {
        return makeErrorResponse(409, "Username exists");
    }
    if (users.size() >= MAX_USERS) {
        return makeErrorResponse(409, "User limit reached");
    }
    User user{};
    user.id = static_cast<int>(users.size()) + 1;
    user.name = username;
    if (!randomBytes(user.salt) || !derive(password, user.salt, user.hash)) {
        return makeErrorResponse(500, "Password hashing failed");
    }
    auto inserted = users.emplace(username, user).first;
    HttpResponse res = issueSession(inserted->second, req, 201);
    if (res.statusCode != 201) {
        users.erase(inserted);
    }
    return res;
#endif
}

// Вход: проверяем блокировку и хеш пароля, не раскрывая существование логина.
static HttpResponse loginUser(const HttpRequest& req, const string& username,
                              const string& password) {
#ifdef TASKMANAGER_POSTGRES
    auto row = storage::findUserByUsername(database::connection(), username);
    if (row && attempts[row->id].lockedUntil > Clock::now()) return makeErrorResponse(429, "Too many attempts");
    User user{};
    bool valid = false;
    if (row && row->passwordSalt) {
        valid = readHex(*row->passwordSalt, user.salt) && readHex(row->passwordHash, user.hash);
    }
    Bytes hash{};
    if (!derive(password, user.salt, hash)) return makeErrorResponse(500, "Password hashing failed");
    if (!valid || !equal(hash, user.hash)) {
        if (row) {
            auto& attempt = attempts[row->id];
            if (++attempt.failures >= 5) { attempt.failures = 0; attempt.lockedUntil = Clock::now() + chrono::seconds(30); }
        }
        return makeErrorResponse(401, "Invalid username or password");
    }
    attempts.erase(row->id);
    user.id = row->id; user.name = row->username; user.teamId = row->teamId;
    return issueSession(user, req, 200);
#else
    auto it = users.find(username);
    if (it != users.end() && it->second.lockedUntil > Clock::now()) {
        return makeErrorResponse(429, "Too many attempts");
    }
    Bytes hash{};
    Bytes dummy{};
    // Для неизвестного логина тоже вычисляем хеш.
    const Bytes* salt = &dummy;
    if (it != users.end()) {
        salt = &it->second.salt;
    }
    if (!derive(password, *salt, hash)) {
        return makeErrorResponse(500, "Password hashing failed");
    }
    if (it == users.end() || !equal(hash, it->second.hash)) {
        if (it != users.end() && ++it->second.failures >= 5) {
            it->second.failures = 0;
            it->second.lockedUntil = Clock::now() + std::chrono::seconds(30);
        }
        return makeErrorResponse(401, "Invalid username or password");
    }
    it->second.failures = 0;
    return issueSession(it->second, req, 200);
#endif
}

HttpResponse authRoute(const HttpRequest& req) {
    if (!req.query.empty()) {
        return makeErrorResponse(400, "Invalid parameters");
    }
    if (req.path == "/api/auth/me") {
        if (req.method != "GET") {
            return makeErrorResponse(405, "Method not allowed");
        }
        auto it = sessions.find(sessionToken(req));
        if (it == sessions.end()) {
            return makeErrorResponse(401, "Authentication required");
        }
        return json(userJson(it->second.userId, it->second.username));
    }
    if (req.path == "/api/auth/logout") {
        if (req.method != "POST") {
            return makeErrorResponse(405, "Method not allowed");
        }
        sessions.erase(sessionToken(req));
        HttpResponse res = json("{\"status\":\"ok\"}");
        res.headers["Set-Cookie"] = "tm_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0";
        return res;
    }
    if (req.path != "/api/auth/register" && req.path != "/api/auth/login") {
        return makeErrorResponse(404, "Not found");
    }
    if (req.method != "POST") {
        return makeErrorResponse(405, "Method not allowed");
    }
    if (!isFormRequest(req)) {
        return makeErrorResponse(415, "Unsupported media type");
    }
    string username, password;
    if (!credentials(req, username, password)) {
        return makeErrorResponse(400, "Invalid credentials format");
    }
    if (req.path == "/api/auth/register") {
        return registerUser(req, username, password);
    }
    return loginUser(req, username, password);
}
} // namespace auth_internal
