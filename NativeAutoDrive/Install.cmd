@echo off
setlocal
set "shell=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe"
if not exist "%shell%" set "shell=pwsh.exe"
"%shell%" -NoProfile -File "%~dp0manage.ps1" -Action Install
if errorlevel 1 pause
