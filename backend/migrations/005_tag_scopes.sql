-- Добавляем личные и командные области тегов
BEGIN;

SET LOCAL search_path = public, pg_catalog;
SET LOCAL lock_timeout = '5s';

SELECT pg_advisory_xact_lock(304, 1);
LOCK TABLE public.tasks, public.task_tags IN SHARE MODE;

ALTER TABLE public.tags ADD COLUMN owner_id INTEGER;
ALTER TABLE public.tags ADD COLUMN team_id INTEGER;

-- Командная задача определяет область по команде, а не по исполнителю
CREATE TEMP VIEW tag_scopes AS
SELECT DISTINCT links.tag_id,
    CASE WHEN tasks.team_id IS NULL THEN tasks.owner_id END AS owner_id,
    tasks.team_id
FROM public.task_tags AS links
JOIN public.tasks ON tasks.id = links.task_id;

-- Не назначаем область наугад, если связей нет или они ведут в разные области
DO $$
BEGIN
    IF EXISTS (
        SELECT 1 FROM public.tags
        WHERE NOT EXISTS (SELECT 1 FROM tag_scopes WHERE tag_id = tags.id)
    ) THEN
        RAISE EXCEPTION 'Cannot determine scope for unlinked tags';
    END IF;

    IF EXISTS (
        SELECT 1 FROM tag_scopes GROUP BY tag_id HAVING count(*) > 1
    ) THEN
        RAISE EXCEPTION 'Cannot determine scope for tags linked to different workspaces';
    END IF;
END;
$$;

UPDATE public.tags
SET owner_id = tag_scopes.owner_id, team_id = tag_scopes.team_id
FROM tag_scopes WHERE tags.id = tag_scopes.tag_id;
DROP VIEW tag_scopes;

ALTER TABLE public.tags
    ADD CONSTRAINT tags_owner_fk FOREIGN KEY (owner_id) REFERENCES public.users (id) ON DELETE RESTRICT,
    ADD CONSTRAINT tags_team_fk FOREIGN KEY (team_id) REFERENCES public.teams (id) ON DELETE CASCADE,
    ADD CONSTRAINT tags_exactly_one_scope CHECK ((owner_id IS NULL) <> (team_id IS NULL)),
    ADD CONSTRAINT tags_name_format CHECK (octet_length(name) <= 200 AND
        name !~ ('[' || chr(1) || '-' || chr(31) || chr(127) || ']'));

-- Имена сравниваем без учёта регистра английских и русских букв, пробелы по краям не учитываем
CREATE FUNCTION public.tag_name_key(value TEXT) RETURNS TEXT
LANGUAGE SQL IMMUTABLE STRICT AS $$
    SELECT translate(btrim(value, ' '),
        'ABCDEFGHIJKLMNOPQRSTUVWXYZАБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ',
        'abcdefghijklmnopqrstuvwxyzабвгдеёжзийклмнопрстуфхцчшщъыьэюя');
$$;

-- При совпадении имён после нормализации останавливаем миграцию, исходные записи остаются как были
DO $$
BEGIN
    IF EXISTS (
        SELECT 1 FROM public.tags
        GROUP BY owner_id, team_id, public.tag_name_key(name) COLLATE "C"
        HAVING count(*) > 1
    ) THEN
        RAISE EXCEPTION 'Duplicate normalized tag names within a workspace';
    END IF;
END;
$$;

ALTER TABLE public.tags DROP CONSTRAINT tags_name_key;

CREATE UNIQUE INDEX tags_personal_name_idx
    ON public.tags (owner_id, (public.tag_name_key(name)) COLLATE "C") WHERE team_id IS NULL;
CREATE UNIQUE INDEX tags_team_name_idx
    ON public.tags (team_id, (public.tag_name_key(name)) COLLATE "C") WHERE owner_id IS NULL;

INSERT INTO public.schema_migrations (version, filename)
VALUES (5, '005_tag_scopes.sql');

COMMIT;
