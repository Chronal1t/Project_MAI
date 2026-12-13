#pragma once
#include <string>
#include <map>
#include <functional>
#include "http.h"

class Router {
public:
    using Handler = std::function<HttpResponse(const HttpRequest&)>;

    void add(const std::string& method, const std::string& path, Handler handler);
    void addPrefix(const std::string& method, const std::string& prefix, Handler handler);
    HttpResponse dispatch(const HttpRequest& req) const;

private:
    std::map<std::string, Handler> routes;
    std::map<std::string, Handler> prefixes;
};
