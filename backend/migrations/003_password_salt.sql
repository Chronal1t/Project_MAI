-- Добавляем отдельное поле для соли пароля. Старые хеши сохраняем
BEGIN;
SET LOCAL search_path = public, pg_catalog;
SET LOCAL lock_timeout = '5s';

ALTER TABLE public.users ADD COLUMN password_salt TEXT;

-- Соль и хеш новых пользователей содержат по 32 байта, записанные как 64 символа hex
ALTER TABLE public.users ADD CONSTRAINT users_password_credentials_format
    CHECK (password_salt IS NULL OR (password_salt ~ '^[0-9a-f]{64}$' AND password_hash ~ '^[0-9a-f]{64}$'));

COMMENT ON COLUMN public.users.password_salt IS 'Соль в шестнадцатеричном виде. NULL у старых записей, для которых соль неизвестна.';

INSERT INTO public.schema_migrations (version, filename)
VALUES (3, '003_password_salt.sql');
COMMIT;
