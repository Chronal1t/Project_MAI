#pragma once
#include "router.h"
// Единственная точка входа для HTTP API. Внутренние обработчики тестируются отдельно.
HttpResponse dispatchAuthenticated(const Router& router, const HttpRequest& req);
