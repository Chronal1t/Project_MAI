#pragma once
#include <string>
#include <map>

using namespace std;

struct HttpRequest {
    string method;
    string path;
    string query;
    string body;
    map<string, string> headers;

    // 0 — нет ошибки; иначе HTTP-код ошибки чтения/разбора.
    int errorStatus = 0;

    string getHeader(const string& key) const;
};

struct HttpResponse {
    int statusCode = 200;
    string contentType = "text/html; charset=utf-8";
    string body;
    map<string, string> headers;

    string toString() const;
};

// false — неверная кодировка, синтаксис или повторяющийся параметр.
bool parseParams(const string& source, map<string, string>& params);
HttpRequest parseHttpRequest(const string& raw);
// 0 — успех; иначе HTTP-код ошибки. Отсутствие длины означает пустое тело.
int getContentLength(const HttpRequest& req, size_t& length);
HttpResponse makeErrorResponse(int statusCode, const string& message);

bool isFormRequest(const HttpRequest& req);
