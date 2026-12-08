#include "http.h"
#include <string>
#include <map>
#include <sstream>
#include <cctype>

using namespace std;

string urlDecode(const string& str) {
    string result;

    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '+') {
            result += ' ';
        }
        else if (str[i] == '%') {
            if (i + 2 >= str.length()) {
                return "";
            }

            int value = 0;

            for (size_t j = 1; j <= 2; ++j) {
                char c = str[i + j];

                if (c >= '0' && c <= '9') {
                    value = value * 16 + (c - '0');
                }
                else if (c >= 'A' && c <= 'F') {
                    value = value * 16 + (c - 'A' + 10);
                }
                else if (c >= 'a' && c <= 'f') {
                    value = value * 16 + (c - 'a' + 10);
                }
                else {
                    return "";
                }
            }

            if (value == 0) {
                return "";
            }

            result += static_cast<char>(value);
            i += 2;
        }
        else {
            result += str[i];
        }
    }

    return result;
}

string extractParam(const string& source, const string& key) {
    istringstream stream(source);
    string param;

    while (getline(stream, param, '&')) {
        size_t pos = param.find('=');

        if (pos == string::npos) {
            continue;
        }

        string paramKey = urlDecode(param.substr(0, pos));

        if (paramKey == key) {
            return urlDecode(param.substr(pos + 1));
        }
    }

    return "";
}

string HttpRequest::getQueryParam(const string& key) const {
    return extractParam(query, key);
}

string HttpRequest::getFormParam(const string& key) const {
    return extractParam(body, key);
}

string HttpResponse::toString() const {
    string statusText;
    switch(statusCode) {
        case 200: statusText = "OK"; break;
        case 201: statusText = "Created"; break;
        case 303: statusText = "See Other"; break;
        case 400: statusText = "Bad Request"; break;
        case 401: statusText = "Unauthorized"; break;
        case 403: statusText = "Forbidden"; break;
        case 404: statusText = "Not Found"; break;
        case 405: statusText = "Method Not Allowed"; break;
        case 409: statusText = "Conflict"; break;
        case 413: statusText = "Content Too Large"; break;
        case 415: statusText = "Unsupported Media Type"; break;
        case 500: statusText = "Internal Server Error"; break;
        default: statusText = "Unknown Error"; break;
    }
    ostringstream os;
    os << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
    os << "Content-Type: " << contentType << "\r\n";
    os << "Content-Length: " << to_string(body.length()) << "\r\n";
    os << "Connection: close\r\n";
    for(const auto& item : headers) {
        os << item.first << ": " << item.second << "\r\n";
    }
    os << "\r\n";
    os << body;

    return os.str();
}

// Приведение названия заголовка к нижнему регистру
static string lowerHeaderName(string name) {
    for (char& c : name) {
        c = static_cast<char>(
            tolower(static_cast<unsigned char>(c))
        );
    }

    return name;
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

    if (firstLineEnd == string::npos ||
        headerEnd == string::npos ||
        firstLineEnd > headerEnd) {
        return HttpRequest();
    }

    // Разбор стартовой строки
    string firstLine = raw.substr(0, firstLineEnd);

    size_t firstSpace = firstLine.find(' ');

    if (firstSpace == string::npos || firstSpace == 0) {
        return HttpRequest();
    }

    size_t secondSpace = firstLine.find(' ', firstSpace + 1);

    if (secondSpace == string::npos ||
        secondSpace == firstSpace + 1 ||
        secondSpace + 1 == firstLine.size()) {
        return HttpRequest();
    }

    req.method = firstLine.substr(0, firstSpace);

    string pathAndQuery = firstLine.substr(
        firstSpace + 1,
        secondSpace - firstSpace - 1
    );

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

        // Проверка допустимых символов названия
        if (key.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyz"
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "0123456789!#$%&'*+-.^_`|~"
        ) != string::npos) {
            return HttpRequest();
        }

        key = lowerHeaderName(key);

        // Удаление крайних пробелов и табуляций
        size_t begin = value.find_first_not_of(" \t");

        if (begin == string::npos) {
            value = "";
        } else {
            value = value.substr(
                begin,
                value.find_last_not_of(" \t") - begin + 1
            );
        }

        // Не допускаем повторяющиеся заголовки
        if (req.headers.find(key) != req.headers.end()) {
            return HttpRequest();
        }

        req.headers[key] = value;

        pos = lineEnd + 2;
    }

    // Извлечение тела запроса
    req.body = raw.substr(headerEnd + 4);

    return req;
}