#pragma once

#include <libpq-fe.h> // РАбота с PostgreSQL
#include <memory> // Умный указатель

namespace storage
{

// Соединение закрывается через PQfinish при выходе из блока
using PostgresConnection = std::unique_ptr<PGconn, decltype(&PQfinish)>;

PostgresConnection openPostgres(const char* passwordPath, const char* applicationName);

} // namespace storage