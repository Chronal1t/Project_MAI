#include "user_repository.h"

#include <stdexcept>
#include <string>

namespace storage
{
namespace
{

using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

QueryResult query(PGconn& connection, const char* sql, int parameterCount, const char* const* parameters)
{
    PGresult* response = PQexecParams(&connection, sql, parameterCount, nullptr,
                                     parameters, nullptr, nullptr, 0);
    QueryResult result(response, &PQclear);
    if (!result)
    {
        throw std::runtime_error(PQerrorMessage(&connection));
    }
    if (PQresultStatus(result.get()) != PGRES_TUPLES_OK)
    {
        throw std::runtime_error(PQresultErrorMessage(result.get()));
    }
    return result;
}

// Проверка шестнадцатеричной строки из 32 байтов
bool isValidHex(const std::string& value)
{
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}

// Читаем результат поиска, если пользователь найден
std::optional<StoredUser> readUser(const PGresult* result)
{
    if (PQntuples(result) == 0)
    {
        return std::nullopt;
    }

    StoredUser user;
    user.id = std::stoi(PQgetvalue(result, 0, 0));
    user.username = PQgetvalue(result, 0, 1);
    user.passwordHash = PQgetvalue(result, 0, 2);
    if (!PQgetisnull(result, 0, 3))
    {
        user.passwordSalt = PQgetvalue(result, 0, 3);
    }
    if (!PQgetisnull(result, 0, 4))
    {
        user.teamId = std::stoi(PQgetvalue(result, 0, 4));
    }
    return user;
}

} // namespace

// Добавление пользователя и получение его ID
std::optional<int> createUser(PGconn& connection, const std::string& username,
    const std::string& passwordHash, const std::string& passwordSalt)
{
    if (username.find_first_not_of(" \t\r\n") == std::string::npos || username.find('\0') != std::string::npos)
    {
        throw std::invalid_argument("Invalid username.");
    }
    if (!isValidHex(passwordHash) || !isValidHex(passwordSalt))
    {
        throw std::invalid_argument("Password hash and salt must contain 64 hexadecimal characters.");
    }

    const char* parameters[] = {username.c_str(), passwordHash.c_str(), passwordSalt.c_str()};
    const char* sql = "INSERT INTO public.users (username, password_hash, password_salt) "
                      "VALUES ($1, $2, $3) ON CONFLICT (username) DO NOTHING RETURNING id";
    QueryResult result = query(connection, sql, 3, parameters);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt; // Логин уже существует
    }
    return std::stoi(PQgetvalue(result.get(), 0, 0));
}

std::optional<StoredUser> findUserByUsername(PGconn& connection, const std::string& username)
{
    if (username.find('\0') != std::string::npos)
    {
        throw std::invalid_argument("Invalid username.");
    }
    const char* parameters[] = {username.c_str()};
    QueryResult result = query(connection,
        "SELECT id, username, password_hash, password_salt, team_id FROM public.users WHERE username = $1",
        1, parameters);
    return readUser(result.get());
}

std::optional<StoredUser> findUserById(PGconn& connection, int id)
{
    const std::string idText = std::to_string(id);
    const char* parameters[] = {idText.c_str()};
    QueryResult result = query(connection,
        "SELECT id, username, password_hash, password_salt, team_id FROM public.users WHERE id = $1",
        1, parameters);
    return readUser(result.get());
}

} // namespace storage
