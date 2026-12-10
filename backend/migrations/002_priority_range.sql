-- Уточнение диапазона приоритета. Существующие данные не изменяем автоматически.
-- Если остались задачи с priority = 0, миграция завершится ошибкой и откатится.
BEGIN;
SET LOCAL search_path = public, pg_catalog;
SET LOCAL lock_timeout = '5s';
ALTER TABLE public.tasks DROP CONSTRAINT tasks_priority_range;
ALTER TABLE public.tasks ADD CONSTRAINT tasks_priority_range CHECK (priority BETWEEN 1 AND 5);
INSERT INTO public.schema_migrations (version, filename)
VALUES (2, '002_priority_range.sql');
COMMIT;
