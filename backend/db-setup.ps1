$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\db-env.ps1"
Set-Location $ProjectRoot
if (-not (Test-Path '.env')) { Copy-Item '.env.example' '.env' }
if (-not (Test-Path $env:TASKMANAGER_PASSWORD_FILE)) {
    # Do not rotate a password for an existing database; initialization only.
    $old = docker compose ps -a -q postgres
    if ($LASTEXITCODE -ne 0) { throw 'Docker Compose is unavailable.' }
    if ($old) { throw 'Existing database found. Restore its original password file in .secrets.' }
    New-Item -ItemType Directory -Force '.secrets' | Out-Null
    $bytes = New-Object byte[] 32
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
    $password = -join ($bytes | ForEach-Object { $_.ToString('x2') })
    [System.IO.File]::WriteAllText($env:TASKMANAGER_PASSWORD_FILE, $password, [System.Text.Encoding]::ASCII)
}
docker compose up -d --wait postgres
if ($LASTEXITCODE -ne 0) { throw 'PostgreSQL container did not start.' }
$container = docker compose ps -q postgres
if ($LASTEXITCODE -ne 0 -or -not $container) { throw 'PostgreSQL container not found.' }
foreach ($file in Get-ChildItem "$ProjectRoot\backend\migrations\*.sql" | Sort-Object Name) {
    $version = [int]($file.Name.Split('_')[0])
    $exists = docker compose exec -T postgres psql -X -Atq -v ON_ERROR_STOP=1 -U $env:PGUSER -d $env:PGDATABASE -c "SELECT to_regclass('public.schema_migrations') IS NOT NULL"
    if ($LASTEXITCODE -ne 0) { throw 'Cannot inspect migration journal.' }
    if ("$exists".Trim() -eq 't') {
        $applied = docker compose exec -T postgres psql -X -Atq -v ON_ERROR_STOP=1 -U $env:PGUSER -d $env:PGDATABASE -c "SELECT 1 FROM public.schema_migrations WHERE version=$version"
        if ($LASTEXITCODE -ne 0) { throw 'Cannot read migration journal.' }
        if ("$applied".Trim() -eq '1') { continue }
    }
    docker cp "$($file.FullName)" "${container}:/tmp/taskmanager_migration_$($file.Name)"
    if ($LASTEXITCODE -ne 0) { throw 'Cannot copy migration.' }
    docker compose exec -T postgres psql -X -v ON_ERROR_STOP=1 -U $env:PGUSER -d $env:PGDATABASE -f "/tmp/taskmanager_migration_$($file.Name)"
    if ($LASTEXITCODE -ne 0) { throw "Migration $($file.Name) failed. No data will be reset automatically." }
}
Write-Host 'DATABASE READY'
