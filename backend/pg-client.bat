@echo off
rem Load libpq from the same MinGW toolchain, or from the explicit PGROOT.
if not defined PGROOT (
    for %%I in (g++.exe) do set "PGROOT=%%~dp$PATH:I.."
)
if not exist "%PGROOT%\include\libpq-fe.h" if not exist "%PGROOT%\include\postgresql\libpq-fe.h" (
    echo libpq headers not found. Set PGROOT to the PostgreSQL client or MinGW prefix.
    exit /b 1
)
set "PGINCLUDE=%PGROOT%\include"
if not exist "%PGINCLUDE%\libpq-fe.h" set "PGINCLUDE=%PGROOT%\include\postgresql"
set "PATH=%PGROOT%\bin;%PATH%"
exit /b 0
