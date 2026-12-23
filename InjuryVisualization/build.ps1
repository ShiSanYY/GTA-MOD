#requires -Version 7.3
param([string]$Zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe",
      [string]$Table="E:\GTA\ModsDev\_tools\openrage-0.2.0-windows-x64\gta6_script_names\natives-gta6-merged.json")
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
Push-Location $PSScriptRoot
$globalCache=$env:ZIG_GLOBAL_CACHE_DIR
$localCache=$env:ZIG_LOCAL_CACHE_DIR
$oldGtaTemp=$env:TEMP
$oldGtaTmp=$env:TMP
try {
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build\tmp')).FullName
    if(!(Test-Path -LiteralPath $Zig)){$Zig=(Get-Command zig).Source}
    $env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\cache"
    $env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
    $sdk='E:\GTA\ModsDev\_tools\VISE-offline-0.9.5'
    New-Item -ItemType Directory -Force -Path build/mock | Out-Null
    $flags=@('cc',"-I$sdk\include",'-std=c++17','-Wall','-Wextra','-Werror','-Os','-s','-fno-exceptions','-fno-rtti','-fms-extensions','-shared')
    & $Zig dlltool -m i386:x86-64 -d src/ViceHook.def -l build/ViceHook.lib
    & $Zig @flags src/plugin.cpp build/ViceHook.lib -o build/InjuryVisualization.dll
    & $Zig @flags tests/mock.cpp -o build/mock/ViceHook.dll
    & $Zig @flags '-DIV_SIM' src/plugin.cpp build/ViceHook.lib -o build/mock/health-test.dll
    python -I tests/verify.py $Table
    Copy-Item -LiteralPath build/InjuryVisualization.dll -Destination build/mock/InjuryVisualization.asi
    Push-Location "$PSScriptRoot\build\mock"
    try {
        & "$sdk\bin\vise-sdk-host.exe" "$PSScriptRoot\build\mock\InjuryVisualization.asi"
    } finally {Pop-Location}
    $hash=(Get-FileHash -LiteralPath build/InjuryVisualization.dll).Hash
    if($hash -ne (Get-FileHash -LiteralPath build/mock/InjuryVisualization.asi).Hash){throw 'Host test mismatch'}
    Write-Output "InjuryVisualization 0.3.0 SHA256 $hash"
} finally {
    $env:TEMP=$oldGtaTemp
    $env:TMP=$oldGtaTmp
    $env:ZIG_GLOBAL_CACHE_DIR=$globalCache
    $env:ZIG_LOCAL_CACHE_DIR=$localCache
    Pop-Location
}
