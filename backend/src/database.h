#pragma once
#ifdef TASKMANAGER_POSTGRES
#include "storage/postgres_connection.h"
#include "storage/storage_scope.h"
#include "storage/task_repository.h"
#include "storage/tag_repository.h"
#include "storage/dependency_repository.h"
#include "storage/user_repository.h"
#include "storage/team_repository.h"
#include "storage/import_repository.h"
#include "models.h"
namespace database {
PGconn& connection();
storage::TaskScope scope();
Task toTask(const storage::StoredTask& row);
void loadWorkspace();
void checkDatabase();
class Request {
    storage::PostgresConnection handle;
    bool finished = false;
public:
    explicit Request(bool readOnly);
    ~Request();
    void commit();
    Request(const Request&) = delete;
    Request& operator=(const Request&) = delete;
};
}
#endif
