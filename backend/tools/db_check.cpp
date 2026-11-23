#include <libpq-fe.h> // Функции для работы с PostgreSQL

#include <cstdlib> // Чтение переменных окружения
#include <fstream> // Чтение файлов
#include <iostream>
#include <iterator> // Чтение содержимого файла с помощью итераторов
#include <memory> // Умный указатель
#include <stdexcept> // Для работы с исключениями
#include <string>

namespace {

// Получение переменных окружения
const char* requiredEnvironment(const char* name) {
    const char* value = std::getenv(name); // Получение переменной

    // Проверка полученного значения
    if (value == nullptr || value[0] == '\0') {
        throw std::runtime_error(std::string("Missing environment variable: ") + name);
    }
    return value;
}

// Считывание пароля из файла
std::string readPassword(const char* path) {
    std::ifstream file(path, std::ios::binary); // std::ios::binary включает чтение исходных байтов, включая символы перевода строки

    // Создание исключения при неудачной попытке открыть файл
    if (!file) {
        throw std::runtime_error(std::string("Cannot open password file: ") + path);
    }

    std::string password((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    // Проверка флага badbit у файлового потока
    if (file.bad()) {
        throw std::runtime_error("Cannot read password file.");
    }

    // Допускаем перевод строки в конце файла, добавленный текстовым редактором.
    while (!password.empty() && (password.back() == '\r' || password.back() == '\n')) {
        password.pop_back();
    }
    if (password.empty() || password.find_first_of("\r\n") != std::string::npos || password.find('\0') != std::string::npos) { // Сравнение != std::string::npos означает, что символ найден
        throw std::runtime_error("Password file must contain one non-empty password line.");
    }
    return password;
}

} // namespace

int main(int argc, char* argv[]) {
    // Проверка количества аргументов
    if (argc > 2) {
        std::cerr << "Usage: db_check [password-file]\n";
        return 2;
    }

    try {
        // Параметры передаются раздельно, чтобы не собирать строку подключения вручную.
        const char* host = requiredEnvironment("PGHOST");
        const char* port = requiredEnvironment("PGPORT");
        const char* database = requiredEnvironment("PGDATABASE");
        const char* user = requiredEnvironment("PGUSER");
        const char* passwordPath = (argc == 2) ? argv[1] : ".secrets/postgres_password.txt"; // Тернарный оператор. Если дополнительным аргументом не был указан путь к файлу с паролем
        const std::string password = readPassword(passwordPath);

        const char* keywords[] = {
            "host", "port", "dbname", "user", "password", "connect_timeout",
            "application_name", "client_encoding", nullptr
        };
        const char* values[] = {
            host, port, database, user, password.c_str(), "5",
            "taskmanager_db_check", "UTF8", nullptr
        }; // c_str - перевод в C-строку

        // Умные указатели освобождают соединение и результат при любом выходе из блока.
        std::unique_ptr<PGconn, decltype(&PQfinish)> connection(PQconnectdbParams(keywords, values, 0), &PQfinish); // decltype получает тип на этапе компиляции. 0 - буквальнаяобработка значения dbname как имени базы
        if (!connection) {
            throw std::runtime_error("Cannot allocate a PostgreSQL connection.");
        }
        if (PQstatus(connection.get()) != CONNECTION_OK) {
            throw std::runtime_error(std::string("Connection failed: ") + PQerrorMessage(connection.get()));
        }

        std::unique_ptr<PGresult, decltype(&PQclear)> result(
            PQexec(connection.get(), "SELECT 1;"), &PQclear);
        if (!result || PQresultStatus(result.get()) != PGRES_TUPLES_OK) {
            throw std::runtime_error(std::string("SELECT 1 failed: ")
                                     + PQerrorMessage(connection.get()));
        }
        if (PQntuples(result.get()) != 1 || PQnfields(result.get()) != 1
            || PQgetisnull(result.get(), 0, 0)
            || std::string(PQgetvalue(result.get(), 0, 0)) != "1") {
            throw std::runtime_error("SELECT 1 returned an unexpected result.");
        } // PQntuples проверка кол-ва строк, PQnfields - столбцов, PQgetisnull - есть ли содержимое, PQgetvalue - содержимого, 

        // При всех пройденных проверках выводим данные о базе и полученный вывод
        std::cout << "Connected to " << PQdb(connection.get())
                  << " at " << PQhost(connection.get()) << ':' << PQport(connection.get())
                  << " as " << PQuser(connection.get()) << '\n';
        std::cout << "SELECT 1 -> " << PQgetvalue(result.get(), 0, 0) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Database check failed: " << error.what() << '\n';
        return 1;
    }
}
