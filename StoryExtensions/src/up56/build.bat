@echo off
setlocal
rem Build gore_limit.asi with MSVC (x64).
rem Run from an "x64 Native Tools Command Prompt for VS 2022", or call
rem vcvars64.bat first.

where cl >nul 2>nul
if errorlevel 1 (
    echo cl.exe was not found.
    echo Open "x64 Native Tools Command Prompt for VS 2022" and run build.bat there,
    echo or call "...\BuildTools\VC\Auxiliary\Build\vcvars64.bat" first.
    exit /b 1
)

cl /nologo /LD /std:c++20 /O2 /GS- /W4 /MT src\gore_limit.cpp /Fe:gore_limit.asi
if errorlevel 1 exit /b 1

echo.
echo Built gore_limit.asi
echo Copy it and gore_limit.ini to ^<Larp^>\mods\ and start the game.
