#pragma once

namespace storage
{

// Личная область: ownerId > 0, teamId = 0. Командная: ownerId = 0, teamId > 0
struct TaskScope
{
    int ownerId = 0;
    int teamId = 0;
};

} // namespace storage
