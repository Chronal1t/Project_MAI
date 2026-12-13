$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\db-env.ps1"
Set-Location $PSScriptRoot
if (-not (Test-Path $env:TASKMANAGER_PASSWORD_FILE)) { throw 'Run backend/db-setup.ps1 first.' }
& "$PSScriptRoot\taskmanager.exe"
exit $LASTEXITCODE
