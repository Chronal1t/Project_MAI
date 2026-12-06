-- Создание таблиц и запись версии миграции в одной транзакции
-- Запускаем через psql с ON_ERROR_STOP=1, чтобы остановиться при первой ошибке
BEGIN;

SET LOCAL search_path = public, pg_catalog; -- Схемы для поиска имён в этой транзакции
SET LOCAL lock_timeout = '5s'; -- Ждём освобождения блокировки до 5 секунд

-- Журнал применённых миграций
-- Если таблица уже есть, останавливаем запуск, чтобы заметить расхождение схем.
CREATE TABLE public.schema_migrations (
    version INTEGER PRIMARY KEY,
    filename TEXT NOT NULL UNIQUE,
    applied_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP
);

-- Хранение команд
CREATE TABLE public.teams (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name TEXT NOT NULL,
    CONSTRAINT teams_name_not_blank CHECK (btrim(name) <> '') -- btrim убирает пробелы по краям перед проверкой
);

-- Хранение пользователей
CREATE TABLE public.users (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    username TEXT NOT NULL UNIQUE,
    password_hash TEXT NOT NULL,
    team_id INTEGER,
    CONSTRAINT users_username_not_blank CHECK (btrim(username) <> ''),
    CONSTRAINT users_password_hash_not_blank CHECK (btrim(password_hash) <> ''),
    CONSTRAINT users_team_fk FOREIGN KEY (team_id) REFERENCES public.teams (id) ON DELETE RESTRICT
);

-- Хранение личных и командных задач
CREATE TABLE public.tasks (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    owner_id INTEGER,
    team_id INTEGER,
    name TEXT NOT NULL,
    priority INTEGER NOT NULL,
    status BOOLEAN NOT NULL DEFAULT FALSE,
    deadline TEXT,
    CONSTRAINT tasks_owner_fk FOREIGN KEY (owner_id) REFERENCES public.users (id) ON DELETE RESTRICT,
    CONSTRAINT tasks_team_fk FOREIGN KEY (team_id) REFERENCES public.teams (id) ON DELETE RESTRICT,
    CONSTRAINT tasks_owner_or_team_required CHECK (owner_id IS NOT NULL OR team_id IS NOT NULL), -- owner_id и team_id образуют 4 случая, 1 из которых неккоректный, это он, проверяем
    CONSTRAINT tasks_name_not_blank CHECK (btrim(name) <> ''),
    CONSTRAINT tasks_priority_range CHECK (priority BETWEEN 0 AND 5),
    CONSTRAINT tasks_deadline_not_blank CHECK (deadline IS NULL OR btrim(deadline) <> '') -- дедлайн может быть NULL, но не может быть пустым
);

-- Сохраняем пояснения к полям и ограничению в самой базе
COMMENT ON COLUMN public.tasks.owner_id IS 'Исполнитель командной задачи. NULL, пока её никто не взял. Для личной задачи указан её владелец.';
COMMENT ON COLUMN public.tasks.team_id IS 'Команда задачи сохраняется при назначении исполнителя. У личной задачи команда не задана.';
COMMENT ON CONSTRAINT tasks_owner_or_team_required ON public.tasks IS 'У задачи должен быть указан пользователь или команда.'; -- Тот самый 1 неккоректный случай
COMMENT ON COLUMN public.tasks.status IS 'FALSE: не завершена; TRUE: завершена.';
COMMENT ON COLUMN public.tasks.deadline IS 'Строковый срок; NULL означает отсутствие срока. Формат строки пока не ограничен.';

-- Хранение тегов
CREATE TABLE public.tags (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name TEXT NOT NULL UNIQUE,
    CONSTRAINT tags_name_not_blank CHECK (btrim(name) <> '')
);

-- Задача - тег
CREATE TABLE public.task_tags (
    task_id INTEGER NOT NULL,
    tag_id INTEGER NOT NULL,
    PRIMARY KEY (task_id, tag_id),
    -- При удалении задачи или тега удаляем связанные пары.
    CONSTRAINT task_tags_task_fk FOREIGN KEY (task_id) REFERENCES public.tasks (id) ON DELETE CASCADE,
    CONSTRAINT task_tags_tag_fk FOREIGN KEY (tag_id) REFERENCES public.tags (id) ON DELETE CASCADE
);

-- Хранение зависимостей
CREATE TABLE public.task_dependencies (
    task_id INTEGER NOT NULL,
    depends_on_id INTEGER NOT NULL,
    PRIMARY KEY (task_id, depends_on_id),
    CONSTRAINT task_dependencies_not_self CHECK (task_id <> depends_on_id), -- Задача не может зависеть от себя, циклы отдельно проверяет Олег
    CONSTRAINT task_dependencies_task_fk FOREIGN KEY (task_id) REFERENCES public.tasks (id) ON DELETE CASCADE,
    -- Сначала снимаем зависимости, затем можно удалить задачу, от которой зависели другие
    CONSTRAINT task_dependencies_prerequisite_fk FOREIGN KEY (depends_on_id) REFERENCES public.tasks (id) ON DELETE RESTRICT
);

COMMENT ON TABLE public.task_dependencies IS
    'Пара (task_id, depends_on_id): первая задача зависит от второй. Циклы нескольких задач проверяет Олег на C++';

-- Индексы для поиска пользователей по команде и задач по owner_id или team_id
-- Индексы по tag_id и depends_on_id помогают искать связи со второй стороны
CREATE INDEX users_team_id_idx ON public.users (team_id);
CREATE INDEX tasks_owner_id_idx ON public.tasks (owner_id);
CREATE INDEX tasks_team_id_idx ON public.tasks (team_id);
CREATE INDEX task_tags_tag_id_idx ON public.task_tags (tag_id);
CREATE INDEX task_dependencies_depends_on_id_idx ON public.task_dependencies (depends_on_id);

-- Записываем версию перед фиксацией транзакции
INSERT INTO public.schema_migrations (version, filename)
VALUES (1, '001_initial_schema.sql');

COMMIT;