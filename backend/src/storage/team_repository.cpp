#include "team_repository.h"

#include <stdexcept>
#include <string>

namespace storage
{
namespace
{

using QueryResult = std::unique_ptr<PGresult, decltype(&PQclear)>;

QueryResult query(PGconn& connection, const char* sql, int parameterCount, const char* const* parameters,
    ExecStatusType expected = PGRES_TUPLES_OK)
{
    PGresult* response = PQexecParams(&connection, sql, parameterCount, nullptr,
                                     parameters, nullptr, nullptr, 0);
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

void executeCommand(PGconn& connection, const char* sql, int parameterCount = 0,
    const char* const* parameters = nullptr)
{
    query(connection, sql, parameterCount, parameters, PGRES_COMMAND_OK);
}

// Если вызывающий уже открыл транзакцию, используем точку сохранения
class TeamTransaction
{
public:
    explicit TeamTransaction(PGconn& connection) : connection(connection)
    {
        PGTransactionStatusType status = PQtransactionStatus(&connection);
        if (status != PQTRANS_IDLE && status != PQTRANS_INTRANS)
        {
            throw std::runtime_error("Cannot start team operation in the current transaction state.");
        }
        nested = (status == PQTRANS_INTRANS);
        executeCommand(connection, nested ? "SAVEPOINT team_repository_operation" : "BEGIN");
    }

    TeamTransaction(const TeamTransaction&) = delete;
    TeamTransaction& operator=(const TeamTransaction&) = delete;

    ~TeamTransaction()
    {
        if (!finished)
        {
            const char* rollback = nested
                ? "ROLLBACK TO SAVEPOINT team_repository_operation; RELEASE SAVEPOINT team_repository_operation"
                : "ROLLBACK";
            PQclear(PQexec(&connection, rollback));
        }
    }

    void finish()
    {
        executeCommand(connection, nested ? "RELEASE SAVEPOINT team_repository_operation" : "COMMIT");
        finished = true;
    }

private:
    PGconn& connection;
    bool nested = false;
    bool finished = false;
};

// Та же блокировка, что используется в task_repository, до блокировок строк
void lockTeamMembership(PGconn& connection)
{
    QueryResult isolation = query(connection, "SHOW transaction_isolation", 0, nullptr);
    if (std::string(PQgetvalue(isolation.get(), 0, 0)) != "read committed")
    {
        throw std::runtime_error("Team membership changes require READ COMMITTED.");
    }
    query(connection, "SELECT pg_advisory_xact_lock(304, 1)", 0, nullptr);
}

// Проверка кода из 24 шестнадцатеричных символов
bool isValidCode(const std::string& code)
{
    return code.size() == 24 && code.find_first_not_of("0123456789abcdef") == std::string::npos;
}

// При вводе кода допускаем большие буквы A-F
std::string normalizeCode(const std::string& code)
{
    std::string lowerCode = code;
    for (char& symbol : lowerCode)
    {
        if (symbol >= 'A' && symbol <= 'F')
        {
            symbol = static_cast<char>(symbol - 'A' + 'a');
        }
    }
    if (!isValidCode(lowerCode))
    {
        throw std::invalid_argument("Invalid team code.");
    }
    return lowerCode;
}

std::optional<StoredTeam> readTeam(const PGresult* result)
{
    if (PQntuples(result) == 0)
    {
        return std::nullopt;
    }

    StoredTeam team;
    team.id = std::stoi(PQgetvalue(result, 0, 0));
    team.name = PQgetvalue(result, 0, 1);
    team.code = PQgetvalue(result, 0, 2);
    return team;
}

} // namespace

// Создание команды и получение её ID
std::optional<int> createTeam(PGconn& connection, const std::string& name, const std::string& code)
{
    if (name.find_first_not_of(" \t\r\n") == std::string::npos || name.find('\0') != std::string::npos)
    {
        throw std::invalid_argument("Invalid team name.");
    }
    if (!isValidCode(code))
    {
        throw std::invalid_argument("Invalid team code.");
    }

    const char* parameters[] = {name.c_str(), code.c_str()};
    const char* sql = "INSERT INTO public.teams (name, code) VALUES ($1, $2) "
                      "ON CONFLICT (code) DO NOTHING RETURNING id";
    QueryResult result = query(connection, sql, 2, parameters);
    if (PQntuples(result.get()) == 0)
    {
        return std::nullopt; // Код уже занят
    }
    return std::stoi(PQgetvalue(result.get(), 0, 0));
}

std::optional<StoredTeam> findTeamById(PGconn& connection, int id)
{
    const std::string idText = std::to_string(id);
    const char* parameters[] = {idText.c_str()};
    QueryResult result = query(connection,
        "SELECT id, name, code FROM public.teams WHERE id = $1", 1, parameters);
    return readTeam(result.get());
}

std::optional<StoredTeam> findTeamByCode(PGconn& connection, const std::string& code)
{
    const std::string lowerCode = normalizeCode(code);

    const char* parameters[] = {lowerCode.c_str()};
    QueryResult result = query(connection,
        "SELECT id, name, code FROM public.teams WHERE code = $1", 1, parameters);
    return readTeam(result.get());
}

std::vector<TeamMember> listTeamMembers(PGconn& connection, int teamId)
{
    if (teamId <= 0)
    {
        throw std::invalid_argument("Team ID must be positive.");
    }

    const std::string teamText = std::to_string(teamId);
    const char* parameters[] = {teamText.c_str()};
    QueryResult result = query(connection,
        "SELECT id, username FROM public.users WHERE team_id = $1 ORDER BY username, id",
        1, parameters);

    // Заполняем список участников из результата запроса
    std::vector<TeamMember> members;
    for (int row = 0; row < PQntuples(result.get()); ++row)
    {
        TeamMember member;
        member.id = std::stoi(PQgetvalue(result.get(), row, 0));
        member.username = PQgetvalue(result.get(), row, 1);
        members.push_back(member);
    }
    return members;
}

JoinTeamResult joinTeam(PGconn& connection, int userId, const std::string& code)
{
    if (userId <= 0)
    {
        throw std::invalid_argument("User ID must be positive.");
    }
    const std::string lowerCode = normalizeCode(code);
    const std::string userText = std::to_string(userId);
    const char* userParameters[] = {userText.c_str()};

    TeamTransaction transaction(connection);
    lockTeamMembership(connection);

    // Проверяем, что пользователь ещё не состоит в команде
    QueryResult user = query(connection, "SELECT team_id FROM public.users WHERE id = $1 FOR UPDATE",
        1, userParameters);
    if (PQntuples(user.get()) == 0)
    {
        transaction.finish();
        return {JoinResult::UserNotFound, std::nullopt};
    }
    if (!PQgetisnull(user.get(), 0, 0))
    {
        transaction.finish();
        return {JoinResult::AlreadyInTeam, std::nullopt};
    }

    // Блокируем найденную команду, чтобы она не исчезла до записи членства
    const char* codeParameters[] = {lowerCode.c_str()};
    QueryResult selected = query(connection,
        "SELECT id, name, code FROM public.teams WHERE code = $1 FOR KEY SHARE", 1, codeParameters);
    std::optional<StoredTeam> team = readTeam(selected.get());
    if (!team)
    {
        transaction.finish();
        return {JoinResult::TeamNotFound, std::nullopt};
    }

    const std::string teamText = std::to_string(team->id);
    const char* parameters[] = {userText.c_str(), teamText.c_str()};
    QueryResult result = query(connection,
        "UPDATE public.users SET team_id = $2 WHERE id = $1 AND team_id IS NULL RETURNING id",
        2, parameters);
    if (PQntuples(result.get()) != 1)
    {
        throw std::runtime_error("Expected to update one locked user.");
    }
    transaction.finish();
    return {JoinResult::Joined, team};
}

LeaveResult leaveTeam(PGconn& connection, int userId, int teamId)
{
    if (userId <= 0 || teamId <= 0)
    {
        throw std::invalid_argument("User and team IDs must be positive.");
    }
    const std::string userText = std::to_string(userId);
    const std::string teamText = std::to_string(teamId);
    const char* parameters[] = {userText.c_str(), teamText.c_str()};
    const char* teamParameters[] = {teamText.c_str()};

    TeamTransaction transaction(connection);
    lockTeamMembership(connection);

    // Сверяем текущую команду с той, из которой пользователь хочет выйти
    QueryResult user = query(connection, "SELECT team_id FROM public.users WHERE id = $1 FOR UPDATE",
        1, parameters);
    if (PQntuples(user.get()) == 0)
    {
        transaction.finish();
        return LeaveResult::UserNotFound;
    }
    if (PQgetisnull(user.get(), 0, 0) || std::stoi(PQgetvalue(user.get(), 0, 0)) != teamId)
    {
        transaction.finish();
        return LeaveResult::TeamChanged;
    }

    // Блокируем команду до проверки последнего участника и возможного удаления
    QueryResult team = query(connection, "SELECT id FROM public.teams WHERE id = $1 FOR UPDATE",
        1, teamParameters);
    if (PQntuples(team.get()) != 1)
    {
        throw std::runtime_error("Expected to find the user's team.");
    }
    QueryResult members = query(connection,
        "SELECT id FROM public.users WHERE team_id = $2 AND id <> $1 LIMIT 1", 2, parameters);
    bool lastMember = (PQntuples(members.get()) == 0);

    executeCommand(connection, "UPDATE public.tasks SET owner_id = NULL WHERE owner_id = $1 AND team_id = $2",
        2, parameters);
    executeCommand(connection, "UPDATE public.users SET team_id = NULL WHERE id = $1 AND team_id = $2",
        2, parameters);

    if (lastMember)
    {
        // Снимаем входящие зависимости, а исходящие связи и привязки тегов уберёт каскад
        executeCommand(connection, "DELETE FROM public.task_dependencies WHERE depends_on_id IN "
            "(SELECT id FROM public.tasks WHERE team_id = $1)", 1, teamParameters);
        executeCommand(connection, "DELETE FROM public.tasks WHERE team_id = $1", 1, teamParameters);
        executeCommand(connection, "DELETE FROM public.teams WHERE id = $1", 1, teamParameters);
    }

    transaction.finish();
    return LeaveResult::Left;
}

} // namespace storage
