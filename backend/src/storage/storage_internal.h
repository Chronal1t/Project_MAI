#pragma once

#include "postgres_connection.h"
#include "storage_scope.h"

#include <stdexcept>
#include <string>

namespace storage::detail
{

using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

inline QueryResult query(PGconn& connection, const char* sql, int count = 0,
    const char* const* parameters = nullptr, ExecStatusType expected = PGRES_TUPLES_OK)
{
    PGresult* response = PQexecParams(&connection, sql, count, nullptr, parameters, nullptr, nullptr, 0);
    QueryResult result(response, &PQclear);
    if (!result)
    {
        throw std::runtime_error(PQerrorMessage(&connection));
    }
    if (PQresultStatus(result.get()) != expected)
    {
        throw std::runtime_error(PQresultErrorMessage(result.get()));
    }
    return result;
}

inline void command(PGconn& connection, const char* sql, int count = 0,
    const char* const* parameters = nullptr)
{
    query(connection, sql, count, parameters, PGRES_COMMAND_OK);
}

// Внутри внешней транзакции откатываем только свою точку сохранения
class Transaction
{
public:
    explicit Transaction(PGconn& connection) : connection(connection)
    {
        PGTransactionStatusType status = PQtransactionStatus(&connection);
        if (status != PQTRANS_IDLE && status != PQTRANS_INTRANS)
        {
            throw std::runtime_error("Cannot start storage operation in the current transaction state.");
        }
        nested = (status == PQTRANS_INTRANS);
        command(connection, nested ? "SAVEPOINT storage_operation" : "BEGIN");
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    ~Transaction()
    {
        if (!finished)
        {
            const char* rollback = nested
                ? "ROLLBACK TO SAVEPOINT storage_operation; RELEASE SAVEPOINT storage_operation"
                : "ROLLBACK";
            PQclear(PQexec(&connection, rollback));
        }
    }

    void finish()
    {
        command(connection, nested ? "RELEASE SAVEPOINT storage_operation" : "COMMIT");
        finished = true;
    }

private:
    PGconn& connection;
    bool nested = false;
    bool finished = false;
};

// Блокировка совпадает с ключом смены статуса, удаления и членства в команде
inline void lockGraph(PGconn& connection)
{
    QueryResult isolation = query(connection, "SHOW transaction_isolation");
    if (std::string(PQgetvalue(isolation.get(), 0, 0)) != "read committed")
    {
        throw std::runtime_error("Storage graph operations require READ COMMITTED.");
    }
    query(connection, "SELECT pg_advisory_xact_lock(304, 1)");
}

inline int scopeId(const TaskScope& scope)
{
    if (scope.ownerId > 0 && scope.teamId == 0)
    {
        return scope.ownerId;
    }
    if (scope.ownerId == 0 && scope.teamId > 0)
    {
        return scope.teamId;
    }
    throw std::invalid_argument("Specify exactly one positive workspace ID.");
}

// Для командной области исполнитель задачи значения не имеет
inline std::string scopeCondition(const TaskScope& scope, const std::string& alias, int placeholder)
{
    scopeId(scope);
    const std::string prefix = alias.empty() ? "" : alias + ".";
    const std::string parameter = "$" + std::to_string(placeholder);
    if (scope.teamId > 0)
    {
        return "(" + prefix + "team_id = " + parameter + ")";
    }
    return "(" + prefix + "owner_id = " + parameter + " AND " + prefix + "team_id IS NULL)";
}

} // namespace storage::detail
