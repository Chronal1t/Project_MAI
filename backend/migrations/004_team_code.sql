-- Добавляем уникальные коды вступления в команды
BEGIN;
SET LOCAL search_path = public, pg_catalog;
SET LOCAL lock_timeout = '5s';

CREATE EXTENSION IF NOT EXISTS pgcrypto WITH SCHEMA public;
ALTER TABLE public.teams ADD COLUMN code TEXT;

-- Для существующих команд выдаём коды из 12 случайных байтов
UPDATE public.teams SET code = encode(gen_random_bytes(12), 'hex') WHERE code IS NULL;

ALTER TABLE public.teams ALTER COLUMN code SET NOT NULL;
ALTER TABLE public.teams ADD CONSTRAINT teams_code_unique UNIQUE (code);
ALTER TABLE public.teams ADD CONSTRAINT teams_code_format CHECK (code ~ '^[0-9a-f]{24}$');

INSERT INTO public.schema_migrations (version, filename)
VALUES (4, '004_team_code.sql');
COMMIT;
