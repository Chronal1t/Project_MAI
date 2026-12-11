# Запускается из PowerShell после запуска сервера через backend/dev.bat.
# Проверяет настоящий HTTP API и удаляет только созданную тестовую задачу.
$ErrorActionPreference = 'Stop'
$base = 'http://127.0.0.1:8080/api/tasks'
$name = 'Smoke-' + [guid]::NewGuid().ToString('N')
$tmp = [System.IO.Path]::GetTempFileName()
$cookie = [System.IO.Path]::GetTempFileName()
$id = $null
$passed = 0

function Check-Http {
    param([string]$Name, [int]$Expected, [string[]]$CurlArgs)
    $status = & curl.exe -sS --max-time 10 -o $tmp -w '%{http_code}' -b $cookie -c $cookie @CurlArgs
    if ($LASTEXITCODE -ne 0 -or [string]$status -ne [string]$Expected) {
        throw "[FAIL] $Name : expected $Expected, received $status"
    }
    $script:passed++
    Write-Host "[OK] $Name ($status)"
}

try {
    Check-Http 'Register smoke user' 201 @('-d', "username=$($name.Substring(0,30))&password=SmokePassword123!", 'http://127.0.0.1:8080/api/auth/register')
    Check-Http 'GET tasks'  200 @($base)
    Check-Http 'POST valid' 201 @('-d', "name=$name&priority=1", $base)
    Check-Http 'GET created' 200 @("${base}?q=$name")
    $found = @(Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json)
    if ($found.Count -ne 1 -or $found[0].name -ne $name) { throw 'Created task not found' }
    $id = $found[0].id
    Check-Http 'POST bad priority' 400 @('-d', 'name=Test&priority=99', $base)
    Check-Http 'POST bad date' 400 @('-d', 'name=Test&priority=1&deadline=2026-02-31', $base)
    Check-Http 'POST bad URL encoding' 400 @('-d', 'name=Test&priority=1&deadline=%ZZ', $base)
    Check-Http 'POST bad UTF8' 400 @('-d', 'name=%FF&priority=1', $base)
    Check-Http 'POST duplicate key' 400 @('-d', 'name=A&name=B&priority=1', $base)
    Check-Http 'POST wrong content type' 415 @('-H', 'Content-Type: application/json', '-d', '{}', $base)
    Check-Http 'GET bad filter' 400 @("${base}?priority=%ZZ")
    Check-Http 'GET combined filters' 200 @("${base}?q=$name&priority=5")
    if ((Get-Content -LiteralPath $tmp -Raw).Trim() -ne '[]') { throw 'Combined filters failed' }
    Check-Http 'DELETE bad id' 400 @('-X', 'DELETE', "${base}/${id}abc")
    Check-Http 'GET still present' 200 @("${base}?q=$name")
    $found = @(Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json)
    if ($found.Count -ne 1 -or $found[0].id -ne $id) { throw 'Invalid DELETE changed data' }
    Check-Http 'GET by ID' 200 @("${base}/$id")
    Check-Http 'PUT valid' 200 @('-X', 'PUT', '-d', "name=$name&priority=3&deadline=2028-02-29", "${base}/$id")
    $edited = Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($edited.priority -ne 3 -or $edited.deadline -ne '2028-02-29') { throw 'Edit failed' }
    Check-Http 'GET by date range' 200 @("${base}?q=$name&deadlineFrom=2028-02-29&deadlineTo=2028-02-29")
    $found = @(Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json)
    if ($found.Count -ne 1 -or $found[0].id -ne $id) { throw 'Date range failed' }
    Check-Http 'GET without deadline' 200 @("${base}?q=$name&deadline=none")
    if ((Get-Content -LiteralPath $tmp -Raw).Trim() -ne '[]') { throw 'No deadline filter failed' }
    Check-Http 'GET reversed range' 400 @("${base}?deadlineFrom=2028-03-01&deadlineTo=2028-02-29")
    Check-Http 'GET case insensitive' 200 @("${base}?q=$($name.ToUpperInvariant())")
    $found = @(Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json)
    if ($found.Count -ne 1 -or $found[0].id -ne $id) { throw 'Case insensitive search failed' }
    Check-Http 'GET stats' 200 @("${base}/stats")
    $statsBefore = Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($statsBefore.total -ne ($statsBefore.done + $statsBefore.undone)) { throw 'Stats totals mismatch' }
    $sum = 0
    foreach ($entry in $statsBefore.byPriority.PSObject.Properties) { $sum += $entry.Value }
    if ($sum -ne $statsBefore.total) { throw 'Priority totals mismatch' }
    Check-Http 'PATCH complete' 200 @('-X', 'PATCH', '-d', 'status=true', "${base}/$id/status")
    $edited = Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($edited.status -ne $true) { throw 'Complete failed' }
    Check-Http 'GET stats after completion' 200 @("${base}/stats")
    $statsAfter = Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($statsAfter.done -ne ($statsBefore.done + 1) -or $statsAfter.undone -ne ($statsBefore.undone - 1)) { throw 'Stats did not update' }
    Check-Http 'PATCH reopen' 200 @('-X', 'PATCH', '-d', 'status=false', "${base}/$id/status")
    $edited = Get-Content -LiteralPath $tmp -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($edited.status -ne $false) { throw 'Reopen failed' }
    Check-Http 'DELETE valid' 200 @('-X', 'DELETE', "${base}/$id")
    Check-Http 'DELETE missing' 404 @('-X', 'DELETE', "${base}/$id")
    $id = $null
    Check-Http 'GET server still running' 200 @($base)
    Write-Host "HTTP checks passed: $passed"
}
finally {
    if ($null -ne $id) {
        & curl.exe -sS --max-time 10 -b $cookie -X DELETE "${base}/$id" | Out-Null
    }
    & curl.exe -sS --max-time 10 -b $cookie -X POST http://127.0.0.1:8080/api/auth/logout | Out-Null
    Remove-Item -LiteralPath $tmp,$cookie -Force
}
