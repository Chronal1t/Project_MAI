$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\db-env.ps1"
Set-Location $ProjectRoot
# A unique database inside the running PostgreSQL container; never modifies production data.
$testDb = 'taskmanager_test_' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$container = docker compose ps -q postgres
if ($LASTEXITCODE -ne 0 -or -not $container) { throw 'Run db-setup.ps1 first.' }
docker compose exec -T postgres createdb -U $env:PGUSER $testDb
if ($LASTEXITCODE -ne 0) { throw 'Cannot create disposable test database.' }
try {
    foreach ($file in Get-ChildItem "$ProjectRoot\backend\migrations\*.sql" | Sort-Object Name) {
        docker cp "$($file.FullName)" "${container}:/tmp/taskmanager_test_migration_$($file.Name)"
        if ($LASTEXITCODE -ne 0) { throw 'Cannot copy migration.' }
        docker compose exec -T postgres psql -X -v ON_ERROR_STOP=1 -U $env:PGUSER -d $testDb -f "/tmp/taskmanager_test_migration_$($file.Name)"
        if ($LASTEXITCODE -ne 0) { throw "Test migration $($file.Name) failed." }
    }
    $env:PGDATABASE = $testDb
    & "$PSScriptRoot\build\tests\database_test.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Database integration test failed.' }
    & "$PSScriptRoot\build\tests\database_test.exe" --verify
    if ($LASTEXITCODE -ne 0) { throw 'Database restart verification failed.' }
} finally {
    docker compose exec -T postgres dropdb -U $env:PGUSER --if-exists $testDb
    if ($LASTEXITCODE -ne 0) { Write-Warning "Could not remove disposable database $testDb" }
}
