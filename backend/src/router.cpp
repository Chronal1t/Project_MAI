#include "router.h"

using namespace std;

void Router::add(const string& method, const string& path, Handler handler) {
    routes[method + " " + path] = handler;
}

void Router::addPrefix(const string& method, const string& prefix, Handler handler) {
    prefixes[method + " " + prefix] = handler;
}

HttpResponse Router::dispatch(const HttpRequest& req) const {
    string key = req.method + " " + req.path;
    auto exact = routes.find(key);
    if (exact != routes.end()) {
        return exact->second(req);
    }

    const Handler* handler = nullptr;
    size_t length = 0;
    for (const auto& route : prefixes) {
        if (route.first.size() > length && key.compare(0, route.first.size(), route.first) == 0) {
            handler = &route.second;
            length = route.first.size();
        }
    }
    if (handler) {
        return (*handler)(req);
    }
    return makeErrorResponse(404, "Not Found");
}
