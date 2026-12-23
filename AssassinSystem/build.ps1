#requires -Version 7.3
param(
 [switch]$CheckOnly,
 [string]$Zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe",
 [string]$Table="E:\GTA\ModsDev\_tools\openrage-0.2.0-windows-x64\gta6_script_names\natives-gta6-merged.json"
)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
$oldLocal=$env:ZIG_LOCAL_CACHE_DIR
$oldGlobal=$env:ZIG_GLOBAL_CACHE_DIR
Push-Location $PSScriptRoot
$oldGtaTemp=$env:TEMP
$oldGtaTmp=$env:TMP
try {
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build\tmp')).FullName
    if(!(Test-Path -LiteralPath $Zig)){$Zig=(Get-Command zig -ErrorAction Stop).Source}
    New-Item -ItemType Directory -Force -Path build,build/mock,dist/mods | Out-Null
    $env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
    $env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\cache"
    $flags=@('cc','-std=c++17','-Wall','-Wextra','-Werror','-Os','-s','-fno-exceptions','-fno-rtti','-fms-extensions')
    & $Zig dlltool -m i386:x86-64 -d src/ViceHook.def -l build/ViceHook.lib
    & $Zig @flags -shared src/plugin.cpp build/ViceHook.lib -o build/AssassinSystem.dll
    & $Zig @flags tests/rules.cpp -o build/tests.exe
    & .\build\tests.exe
    & $Zig @flags tests/credit.cpp -o build/credit.exe
    & .\build\credit.exe
    & $Zig @flags -shared tests/mock.cpp -o build/mock/ViceHook.dll
    python -I tests/verify.py $Table
    if($LASTEXITCODE){throw "Verification failed"}
    python -I tests/phone_trace.py
    if($CheckOnly){Get-FileHash -LiteralPath build/AssassinSystem.dll;return}
    Copy-Item -LiteralPath build/AssassinSystem.dll -Destination dist/mods/AssassinSystem.asi
    Copy-Item -LiteralPath AssassinSystem.ini -Destination dist/mods/
    Get-FileHash -LiteralPath dist/mods/AssassinSystem.asi
}finally {
    $env:TEMP=$oldGtaTemp
    $env:TMP=$oldGtaTmp
    $env:ZIG_LOCAL_CACHE_DIR=$oldLocal
    $env:ZIG_GLOBAL_CACHE_DIR=$oldGlobal
    Pop-Location
}
