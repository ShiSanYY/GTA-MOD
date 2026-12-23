@echo off
setlocal DisableDelayedExpansion
set "shell=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe"
if not exist "%shell%" set "shell=%ProgramFiles%\PowerShell\7\pwsh.exe"
if not exist "%shell%" (
    echo PowerShell 7.3 or later was not found in the local runtime or Program Files.
    if "%~1"=="" pause
    exit /b 1
)
if /i "%~1"=="--check" goto check
if not "%~1"=="" exit /b 2
"%shell%" -NoProfile -NoLogo -File "%~dp0Trial.ps1" -Play
set "result=%errorlevel%"
if not "%result%"=="0" pause
exit /b %result%

:check
"%shell%" -NoProfile -NoLogo -File "%~dp0Trial.ps1"
exit /b %errorlevel%
