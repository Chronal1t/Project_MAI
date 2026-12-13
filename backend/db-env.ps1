# Read the same database configuration that Docker Compose uses.
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$Config = @{ POSTGRES_DB = 'taskmanager'; POSTGRES_USER = 'taskmanager_admin'; POSTGRES_PORT = '5432' }
$envFile = Join-Path $ProjectRoot '.env'
if (Test-Path $envFile) {
    foreach ($line in Get-Content -LiteralPath $envFile -Encoding UTF8) {
        if ($line -match '^\s*(POSTGRES_DB|POSTGRES_USER|POSTGRES_PORT)\s*=\s*(.*?)\s*$') {
            $Config[$Matches[1]] = $Matches[2].Trim().Trim('"').Trim("'")
        }
    }
}
foreach ($key in @('POSTGRES_DB', 'POSTGRES_USER', 'POSTGRES_PORT')) {
    $value = [Environment]::GetEnvironmentVariable($key)
    if ($value) { $Config[$key] = $value }
    [Environment]::SetEnvironmentVariable($key, $Config[$key], 'Process')
}
if ($Config.POSTGRES_DB -notmatch '^[a-zA-Z_][a-zA-Z0-9_]{0,62}$' -or
    $Config.POSTGRES_USER -notmatch '^[a-zA-Z_][a-zA-Z0-9_]{0,62}$' -or
    $Config.POSTGRES_PORT -notmatch '^\d{1,5}$' -or [int]$Config.POSTGRES_PORT -lt 1 -or [int]$Config.POSTGRES_PORT -gt 65535) {
    throw 'Invalid POSTGRES_DB, POSTGRES_USER or POSTGRES_PORT.'
}
$env:PGHOST = '127.0.0.1'
$env:PGPORT = $Config.POSTGRES_PORT
$env:PGDATABASE = $Config.POSTGRES_DB
$env:PGUSER = $Config.POSTGRES_USER
$env:TASKMANAGER_PASSWORD_FILE = Join-Path $ProjectRoot '.secrets\postgres_password.txt'
