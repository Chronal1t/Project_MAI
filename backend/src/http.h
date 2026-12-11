#pragma once
#include <string>
#include <cstddef>
#include <map>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query;
    std::string body;
    std::map<std::string, std::string> headers;

    // 0 — нет ошибки; иначе HTTP-код ошибки чтения/разбора.
    int errorStatus = 0;

    std::string getHeader(const std::string& key) const;
};

struct HttpResponse {
    int statusCode = 200;
    std::string contentType = "text/html; charset=utf-8";
    std::string body;
    std::map<std::string, std::string> headers;

    std::string toString() const;
};

// false — неверная кодировка, синтаксис или повторяющийся параметр.
bool parseParams(const std::string& source, std::map<std::string, std::string>& params);
HttpRequest parseHttpRequest(const std::string& raw);
// 0 — успех; иначе HTTP-код ошибки. Отсутствие длины означает пустое тело.
int getContentLength(const HttpRequest& req, std::size_t& length);
HttpResponse makeErrorResponse(int statusCode, const std::string& message);

bool isFormRequest(const HttpRequest& req);
