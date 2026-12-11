#include "task_repository.h"

#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char* argv[]) // argv[1] - ID, argv[2] - путь к файлу пароля, если его указали
{
    // Проверка ID команды из командной строки
    int teamId = 0;
    if (argc == 2 || argc == 3)
    {
        const std::string team = argv[1];
        if (!team.empty() && team.find_first_not_of("0123456789") == std::string::npos)
        {
            try
            {
                teamId = std::stoi(team);
            }
            catch (const std::out_of_range&)
            {
                teamId = 0;
            }
        }
    }
    if (teamId <= 0)
    {
        std::cerr << "Usage: task_storage_check <test-team-id> [password-file]\n";
        return 2;
    }

    const char* passwordPath = ".secrets/postgres_password.txt";
    if (argc == 3)
    {
        passwordPath = argv[2];
    }

    try
    {
        // Создаём свободную командную задачу без срока
        storage::NewTask task;
        task.teamId = teamId;
        task.name = "Проверка записи: задача 'без исполнителя'";
        task.priority = 5;

        int id;
        {
            storage::PostgresConnection connection =
                storage::openPostgres(passwordPath, "taskmanager_storage_check");
            id = storage::createTask(*connection, task);
        } // Закрываем соединение после вставки

        // Открываем новое соединение и сверяем сохранённые поля
        storage::PostgresConnection connection =
            storage::openPostgres(passwordPath, "taskmanager_storage_check");
        std::optional<storage::StoredTask> saved = storage::findTaskById(*connection, id);
        if (!saved.has_value())
        {
            throw std::runtime_error("Task not found after reconnect.");
        }
        if (saved->id != id || saved->ownerId != task.ownerId || saved->teamId != task.teamId ||
            saved->name != task.name || saved->priority != task.priority || saved->status ||
            saved->deadline != task.deadline)
        {
            throw std::runtime_error("Saved task differs from the inserted task.");
        }
        // ID 0 в новой тестовой базе ещё не выдавался
        if (storage::findTaskById(*connection, 0).has_value())
        {
            throw std::runtime_error("Expected task ID 0 to be absent in the test database.");
        }

        std::cout << "Task " << id << " saved and read after reconnect. Missing task check passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Task storage check failed: " << error.what() << '\n';
        return 1;
    }
}
