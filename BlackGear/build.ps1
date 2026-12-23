param([string]$Zig = "E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe")
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$oldGlobal=$env:ZIG_GLOBAL_CACHE_DIR
$oldLocal=$env:ZIG_LOCAL_CACHE_DIR
$oldGtaTemp=$env:TEMP
$oldGtaTmp=$env:TMP
try {
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build\tmp')).FullName
    if (!(Test-Path -LiteralPath $Zig)) { $Zig=(Get-Command zig).Source }
    New-Item -Path build -ItemType Directory -Force | Out-Null
    $env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\cache"
    $env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
    $options=@('cc','-std=c++17','-Wall','-Wextra','-Werror','-Os','-fno-exceptions','-fno-rtti','-s')
    & $Zig dlltool -m i386:x86-64 -d src/ViceHook.def -l build/ViceHook.lib
    if ($LASTEXITCODE) { throw 'Import library failed' }
    & $Zig @options tests/integration.cpp -o build/integration.exe
    if ($LASTEXITCODE) { throw 'Test build failed' }
    & .\build\integration.exe
    if ($LASTEXITCODE) { throw 'Integration tests failed' }
    & $Zig @options -shared src/plugin.cpp build/ViceHook.lib -o build/BlackGear.dll
    if ($LASTEXITCODE) { throw 'Plugin build failed' }
    New-Item -Path dist/mods -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath build/BlackGear.dll -Destination dist/mods/BlackGear.asi
    New-Item -Path build/mock -ItemType Directory -Force | Out-Null
    & $Zig cc -Wall -Wextra -Werror -Os -s -shared tests/loader.c -o build/mock/ViceHook.dll
    if ($LASTEXITCODE) { throw 'Mock build failed' }
    python -I tests/smoke.py
    if ($LASTEXITCODE) { throw 'Windows loader test failed' }
    Get-FileHash -LiteralPath dist/mods/BlackGear.asi
} finally {
    $env:TEMP=$oldGtaTemp
    $env:TMP=$oldGtaTmp
    $env:ZIG_GLOBAL_CACHE_DIR=$oldGlobal
    $env:ZIG_LOCAL_CACHE_DIR=$oldLocal
    Pop-Location
}
