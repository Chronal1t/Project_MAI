#pragma once

#include <libpq-fe.h>
#include <memory>

namespace storage
{

// Соединение закрывается через PQfinish при выходе из блока
using PostgresConnection = std::unique_ptr<PGconn, decltype(&PQfinish)>;

PostgresConnection openPostgres(const char* passwordPath, const char* applicationName);

} // namespace storage
