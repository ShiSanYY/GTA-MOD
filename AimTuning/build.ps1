#requires -Version 7.3
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\AimTuning'){throw 'Unexpected project root'}
$old=@($env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR)
Push-Location -LiteralPath $PSScriptRoot
try {
    $r='E:\GTA\VODKA'
    $sdk='E:\GTA\ModsDev\_tools\VISE-offline-0.9.5'
    $zig='E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe'
    if((Get-FileHash "$r\vodka.exe").Hash -ine '815b6ab5012f08f1cb6d917ce56204da7303aa794b2c5ef74b22354ab74ecb87'){throw 'Review changed VODKA before building'}
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path "$PSScriptRoot\build\tmp").FullName
    $env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\global"
    $env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
    New-Item -ItemType Directory -Force -Path dist | Out-Null
    $map=(Get-Content -Raw "$r\profiles\natives.1.0.2.1.json"|ConvertFrom-Json).natives
    $catalog=Get-Content -Raw "$sdk\include\vise_natives.hpp"
    $used=[regex]::Matches((Get-Content src\plugin.cpp -Raw),'[A-Z]+::[A-Z_]{5,}') | ForEach-Object Value | Sort-Object -Unique
    foreach($name in $used){
        $entry=@($map | Where-Object name -eq $name)
        if($entry.Count -ne 1 -or !$catalog.Contains("$(($name -split '::')[1]) = $($entry[0].hash)ULL;")){throw "Unknown native $name"}
    }
    "PASS $($used.Count) VISE native hashes"
    $flags=@('c++',"-I$sdk\include",'-std=c++17','-Wall','-Wextra','-Werror','-Os','-s','-fno-exceptions','-fno-rtti','-luser32')
    & $zig @flags -shared src/plugin.cpp -o build/AimTuning.dll
    if($LASTEXITCODE){throw 'Build failed'}
    & $zig @flags -UNDEBUG tests/check.cpp -o build/check.exe
    if($LASTEXITCODE){throw 'Test build failed'}
    Copy-Item -LiteralPath build/AimTuning.dll -Destination dist/AimTuning.asi
    & .\build\check.exe
    if($LASTEXITCODE){throw 'Tests failed'}
    Get-FileHash dist/AimTuning.asi
} finally {
    Pop-Location
    $env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR=$old
}
