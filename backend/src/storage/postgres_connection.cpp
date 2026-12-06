#include "postgres_connection.h"

#include <cstdlib> // Чтение переменных окружения
#include <fstream> // Чтение файлов
#include <stdexcept> // Для работы с исключениями
#include <string>

namespace storage
{
namespace
{

// Получение переменных окружения
const char* requiredEnvironment(const char* name)
{
    const char* value = std::getenv(name); // Получение переменной

    // Проверка полученного значения
    if (value == nullptr || value[0] == '\0')
    {
        throw std::runtime_error(std::string("Missing environment variable: ") + name);
    }
    return value;
}

// Считывание пароля из файла
std::string readPassword(const char* path)
{
    std::ifstream file(path, std::ios::binary); // Читаем исходные байты файла

    // Создание исключения при неудачной попытке открыть файл
    if (!file)
    {
        throw std::runtime_error(std::string("Cannot open password file: ") + path);
    }

    std::string password;
    char symbol;
    while (file.get(symbol))
    {
        password += symbol;
    }

    // Проверка флага badbit у файлового потока
    if (file.bad())
    {
        throw std::runtime_error("Cannot read password file.");
    }

    // Допускаем перевод строки в конце файла, добавленный текстовым редактором
    while (!password.empty() && (password.back() == '\r' || password.back() == '\n'))
    {
        password.pop_back();
    }
    // Пароль должен быть одной непустой строкой без нулевых байтов
    if (password.empty() || password.find_first_of("\r\n") != std::string::npos ||
        password.find('\0') != std::string::npos)
    {
        throw std::runtime_error("Password file must contain one non-empty password line.");
    }
    return password;
}

} // namespace

PostgresConnection openPostgres(const char* passwordPath, const char* applicationName)
{
    // Параметры передаются раздельно, чтобы не собирать строку подключения вручную
    const char* host = requiredEnvironment("PGHOST");
    const char* port = requiredEnvironment("PGPORT");
    const char* database = requiredEnvironment("PGDATABASE");
    const char* user = requiredEnvironment("PGUSER");
    const std::string password = readPassword(passwordPath);

    const char* keywords[] =
    {
        "host", "port", "dbname", "user", "password", "connect_timeout",
        "application_name", "client_encoding", nullptr
    };
    const char* values[] =
    {
        host, port, database, user, password.c_str(), "5",
        applicationName, "UTF8", nullptr
    };

    // Передаём 0, чтобы dbname воспринималось как обычное имя базы
    PGconn* handle = PQconnectdbParams(keywords, values, 0);
    PostgresConnection connection(handle, &PQfinish);
    if (!connection)
    {
        throw std::runtime_error("Cannot allocate a PostgreSQL connection.");
    }
    if (PQstatus(connection.get()) != CONNECTION_OK)
    {
        throw std::runtime_error(std::string("Connection failed: ") + PQerrorMessage(connection.get()));
    }
    return connection;
}

} // namespace storage
