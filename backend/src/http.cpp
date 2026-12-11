#include "http.h"
#include "validation.h"
#include <sstream>

using namespace std;

static bool urlDecode(const string& str, string& result) {
    result.clear();
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '+') {
            result += ' ';
        } else if (str[i] == '%') {
            if (str.size() - i < 3) {
                return false;
            }
            int value = 0;
            for (size_t j = 1; j <= 2; ++j) {
                char c = str[i + j];
                int digit;
                if (c >= '0' && c <= '9') {
                    digit = c - '0';
                } else if (c >= 'A' && c <= 'F') {
                    digit = c - 'A' + 10;
                } else if (c >= 'a' && c <= 'f') {
                    digit = c - 'a' + 10;
                } else {
                    return false;
                }
                value = value * 16 + digit;
            }
            if (value == 0) {
                return false;
            }
            result += static_cast<char>(value);
            i += 2;
        } else {
            if (str[i] == '\0') {
                return false;
            }
            result += str[i];
        }
    }
    return isValidUtf8(result);
}

bool parseParams(const string& source, map<string, string>& params) {
    params.clear();
    istringstream stream(source);
    string param;
    while (getline(stream, param, '&')) {
        if (param.empty()) {
            continue;
        }
        size_t pos = param.find('=');
        string key, value;
        if (pos == string::npos || !urlDecode(param.substr(0, pos), key) || key.empty() ||
            !urlDecode(param.substr(pos + 1), value) || params.find(key) != params.end()) {
            params.clear();
            return false;
        }
        params[key] = value;
    }
    return true;
}

static bool isToken(const string& text) {
    return !text.empty() &&
           text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                  "0123456789!#$%&'*+-.^_`|~") == string::npos;
}

static bool validHeaderValue(const string& value) {
    for (unsigned char c : value) {
        if ((c < 32 && c != '\t') || c == 127) {
            return false;
        }
    }
    return true;
}

// Приведение названия заголовка к нижнему регистру
static string lowerHeaderName(string name) {
    for (char& c : name) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }

    return name;
}

string HttpResponse::toString() const {
    string statusText;
    switch (statusCode) {
    case 200:
        statusText = "OK";
        break;
    case 201:
        statusText = "Created";
        break;
    case 303:
        statusText = "See Other";
        break;
    case 400:
        statusText = "Bad Request";
        break;
    case 401:
        statusText = "Unauthorized";
        break;
    case 403:
        statusText = "Forbidden";
        break;
    case 404:
        statusText = "Not Found";
        break;
    case 408:
        statusText = "Request Timeout";
        break;
    case 405:
        statusText = "Method Not Allowed";
        break;
    case 409:
        statusText = "Conflict";
        break;
    case 413:
        statusText = "Content Too Large";
        break;
    case 415:
        statusText = "Unsupported Media Type";
        break;
    case 417:
        statusText = "Expectation Failed";
        break;
    case 429:
        statusText = "Too Many Requests";
        break;
    case 431:
        statusText = "Request Header Fields Too Large";
        break;
    case 500:
        statusText = "Internal Server Error";
        break;
    default:
        statusText = "Unknown Error";
        break;
    }
    ostringstream os;
    os << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
    os << "Content-Type: "
       << (validHeaderValue(contentType) ? contentType : "application/octet-stream") << "\r\n";
    os << "Content-Length: " << to_string(body.length()) << "\r\n";
    os << "Connection: close\r\n";
    for (const auto& item : headers) {
        string key = lowerHeaderName(item.first);
        if (!isToken(item.first) || !validHeaderValue(item.second) || key == "content-length" ||
            key == "content-type" || key == "connection" || key == "transfer-encoding") {
            continue;
        }
        os << item.first << ": " << item.second << "\r\n";
    }
    os << "\r\n";
    os << body;

    return os.str();
}

// Получение значения заголовка
string HttpRequest::getHeader(const string& key) const {
    auto it = headers.find(lowerHeaderName(key));

    if (it == headers.end()) {
        return "";
    }

    return it->second;
}

HttpRequest parseHttpRequest(const string& raw) {
    HttpRequest req;

    // Определение границ заголовков
    size_t firstLineEnd = raw.find("\r\n");
    size_t headerEnd = raw.find("\r\n\r\n");

    if (firstLineEnd == string::npos || headerEnd == string::npos || firstLineEnd > headerEnd) {
        return HttpRequest();
    }

    // Разбор стартовой строки
    string firstLine = raw.substr(0, firstLineEnd);

    size_t firstSpace = firstLine.find(' ');

    if (firstSpace == string::npos || firstSpace == 0) {
        return HttpRequest();
    }

    size_t secondSpace = firstLine.find(' ', firstSpace + 1);

    if (secondSpace == string::npos || secondSpace == firstSpace + 1 ||
        secondSpace + 1 == firstLine.size()) {
        return HttpRequest();
    }

    req.method = firstLine.substr(0, firstSpace);
    string version = firstLine.substr(secondSpace + 1);
    if (!isToken(req.method) || (version != "HTTP/1.1" && version != "HTTP/1.0")) {
        return HttpRequest();
    }

    string pathAndQuery = firstLine.substr(firstSpace + 1, secondSpace - firstSpace - 1);

    // Поддерживаем обычные запросы к локальному HTTP-серверу.
    if (pathAndQuery.empty() || pathAndQuery[0] != '/') {
        return HttpRequest();
    }
    for (unsigned char c : pathAndQuery) {
        if (c <= 32 || c == 127 || c == '#') {
            return HttpRequest();
        }
    }

    // Разделение пути и query-параметров
    size_t qPos = pathAndQuery.find('?');
    req.path = pathAndQuery.substr(0, qPos);

    if (qPos != string::npos) {
        req.query = pathAndQuery.substr(qPos + 1);
    }

    // Разбор заголовков
    size_t pos = firstLineEnd + 2;

    while (pos < headerEnd) {
        size_t lineEnd = raw.find("\r\n", pos);

        if (lineEnd == string::npos || lineEnd > headerEnd) {
            return HttpRequest();
        }

        string line = raw.substr(pos, lineEnd - pos);
        size_t colon = line.find(':');

        if (colon == string::npos || colon == 0) {
            return HttpRequest();
        }

        string key = line.substr(0, colon);
        string value = line.substr(colon + 1);

        if (!isToken(key) || !validHeaderValue(value)) {
            return HttpRequest();
        }

        key = lowerHeaderName(key);

        // Удаление крайних пробелов и табуляций
        size_t begin = value.find_first_not_of(" \t");

        if (begin == string::npos) {
            value = "";
        } else {
            value = value.substr(begin, value.find_last_not_of(" \t") - begin + 1);
        }

        // Не допускаем повторяющиеся заголовки
        if (req.headers.find(key) != req.headers.end()) {
            return HttpRequest();
        }

        req.headers[key] = value;

        pos = lineEnd + 2;
    }

    if (version == "HTTP/1.1" && req.getHeader("Host").empty()) {
        return HttpRequest();
    }

    // Извлечение тела запроса
    req.body = raw.substr(headerEnd + 4);

    return req;
}

int getContentLength(const HttpRequest& req, size_t& length) {
    length = 0;
    const size_t MAX_BODY_SIZE = 10 * 1024 * 1024;
    if (req.headers.find("transfer-encoding") != req.headers.end()) {
        return 400;
    }
    if (req.headers.find("expect") != req.headers.end()) {
        return 417;
    }
    auto it = req.headers.find("content-length");
    if (it == req.headers.end()) {
        return 0;
    }
    const string& value = it->second;
    if (value.empty() || value.find_first_not_of("0123456789") != string::npos) {
        return 400;
    }
    // Ограничиваем число до переполнения, а не после него.
    for (char c : value) {
        size_t digit = static_cast<size_t>(c - '0');
        if (length > (MAX_BODY_SIZE - digit) / 10) {
            return 413;
        }
        length = length * 10 + digit;
    }
    return 0;
}

HttpResponse makeErrorResponse(int statusCode, const string& message) {
    HttpResponse res;
    res.statusCode = statusCode;
    res.contentType = "application/json";
    // Сообщения передаются только из констант сервера, не из запроса.
    res.body = "{\"error\":\"" + message + "\"}";
    return res;
}

bool isFormRequest(const HttpRequest& req) {
    string type = req.getHeader("Content-Type");
    type = type.substr(0, type.find(';'));
    size_t first = type.find_first_not_of(" \t");
    if (first == string::npos) {
        return false;
    }
    type = type.substr(first, type.find_last_not_of(" \t") - first + 1);
    for (char& c : type) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return type == "application/x-www-form-urlencoded";
}
