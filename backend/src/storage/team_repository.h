#pragma once

#include "postgres_connection.h"
#include <optional>
#include <string>
#include "array_list.h"

namespace storage
{

struct StoredTeam
{
    int id;
    std::string name;
    std::string code;
};

struct TeamMember
{
    int id;
    std::string username;
};

// Код получаем готовым в нижнем регистре. Занятый код даёт std::nullopt
std::optional<int> createTeam(PGconn& connection, const std::string& name, const std::string& code);

std::optional<StoredTeam> findTeamById(PGconn& connection, int id);
std::optional<StoredTeam> findTeamByCode(PGconn& connection, const std::string& code);

// Получаем ID и логины участников команды
ArrayList<TeamMember> listTeamMembers(PGconn& connection, int teamId);

enum class JoinResult
{
    Joined,
    UserNotFound,
    TeamNotFound,
    AlreadyInTeam
};

struct JoinTeamResult
{
    JoinResult result;
    std::optional<StoredTeam> team;
};

enum class LeaveResult
{
    Left,
    UserNotFound,
    TeamChanged
};

// Операции членства используют общую блокировку графа в READ COMMITTED
JoinTeamResult joinTeam(PGconn& connection, int userId, const std::string& code);

// При выходе последнего участника удаляем команду и её задачи
LeaveResult leaveTeam(PGconn& connection, int userId, int teamId);

} // namespace storage
