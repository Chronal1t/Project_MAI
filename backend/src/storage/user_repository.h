#pragma once

#include "postgres_connection.h"
#include <optional>
#include <string>

namespace storage
{

struct StoredUser
{
    int id;
    std::string username;
    std::string passwordHash;
    std::optional<std::string> passwordSalt; // У старых пользователей соль может отсутствовать
    int teamId = 0;
};

// Соль и хеш получаем готовыми в формате 64 символов hex. Занятый логин даёт std::nullopt
std::optional<int> createUser(PGconn& connection, const std::string& username,
    const std::string& passwordHash, const std::string& passwordSalt);

std::optional<StoredUser> findUserByUsername(PGconn& connection, const std::string& username);
std::optional<StoredUser> findUserById(PGconn& connection, int id);

} // namespace storage
