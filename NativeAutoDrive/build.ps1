param([string]$Zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe",
      [string]$Vodka="E:\GTA\VODKA")
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
$old1=$env:ZIG_GLOBAL_CACHE_DIR
$old2=$env:ZIG_LOCAL_CACHE_DIR
$oldGtaTemp=$env:TEMP
$oldGtaTmp=$env:TMP
try {
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build\tmp')).FullName
    if (!(Test-Path -LiteralPath $Zig)) { $Zig=(Get-Command zig).Source }
    New-Item -ItemType Directory -Path build,dist/mods -Force | Out-Null
    $env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\zig-cache"
    $env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
    $include='E:\GTA\ModsDev\_tools\VISE-offline-0.9.5\include'
    if(!(Test-Path -LiteralPath "$include\vise.h")){throw 'Missing VISE 0.9.5 SDK'}
    & .\src\make-hud.ps1
    $opts=@('cc',"-I$include",'-std=c++17' ,'-Wall','-Wextra','-Werror','-Os','-s','-fno-rtti','-fno-exceptions')
    & $Zig dlltool -m i386:x86-64 -d src/ViceHook.def -l build/ViceHook.lib
    if($LASTEXITCODE){throw 'Import library failed'}
    & $Zig @opts -shared src/plugin.cpp build/ViceHook.lib -o build/NativeAutoDrive.dll
    if($LASTEXITCODE){throw 'Plugin build failed'}
    & $Zig @opts tests/integration.cpp -o build/tests.exe
    if($LASTEXITCODE){throw 'Test build failed'}
    & .\build\tests.exe
    if($LASTEXITCODE){throw 'Integration test failed'}
    & .\build\tests.exe vise
    if($LASTEXITCODE){throw 'VISE integration test failed'}
    python -I tests/verify.py $Vodka
    if($LASTEXITCODE){throw 'Compatibility check failed'}
    New-Item -ItemType Directory -Path build/mock -Force | Out-Null
    & $Zig cc -Wall -Wextra -Werror -Os -s -shared tests/loader.c -o build/mock/ViceHook.dll
    if($LASTEXITCODE){throw 'Test host build failed'}
    python -I tests/loader.py
    if($LASTEXITCODE){throw 'Windows load test failed'}
    # Test the VISE entry point with the isolated ViceHook stub, never the game.
    Copy-Item -LiteralPath build/NativeAutoDrive.dll -Destination build/mock/NativeAutoDrive.asi -Force
    $hostTool=Join-Path (Split-Path $include) 'bin\vise-sdk-host.exe'
    Push-Location "$PSScriptRoot\build\mock"
    try {
        & $hostTool "$PSScriptRoot\build\mock\NativeAutoDrive.asi"
        if($LASTEXITCODE){throw 'VISE plugin entry check failed'}
    } finally {Pop-Location}
    Copy-Item -LiteralPath build/NativeAutoDrive.dll -Destination dist/mods/NativeAutoDrive.asi
    Get-FileHash -LiteralPath dist/mods/NativeAutoDrive.asi
} finally {
    $env:TEMP=$oldGtaTemp
    $env:TMP=$oldGtaTmp
    $env:ZIG_GLOBAL_CACHE_DIR=$old1
    $env:ZIG_LOCAL_CACHE_DIR=$old2
    Pop-Location
}
