#requires -Version 7
# SPDX-License-Identifier: GPL-3.0-only
& {
$ErrorActionPreference='Stop'
$previous=@($env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR)
Push-Location -LiteralPath $PSScriptRoot
try {
    $tools=Join-Path (Split-Path $PSScriptRoot) '_tools'
    $zig="$tools\zig-x86_64-windows-0.14.1\zig.exe"
    $sdk="$tools\VISE-offline-0.9.5"
    $runtime='E:\GTA\VODKA'
    if(!(Test-Path -LiteralPath '..\DriverWheel\src\hud.hpp')){throw 'Also check out /DriverWheel/src/hud.hpp'}
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force "$PWD\build\tmp").FullName
    $env:ZIG_GLOBAL_CACHE_DIR="$PWD\build\global"
    $env:ZIG_LOCAL_CACHE_DIR="$PWD\build\local"
    $opts=@('c++',"-I$sdk\include",'-std=c++17','-Wall','-Wextra','-Werror','-Os','-s','-fno-exceptions','-fno-rtti')
    $map=Get-Content -Raw -LiteralPath "$runtime\profiles\natives.1.0.2.1.json"|ConvertFrom-Json
    $catalog=Get-Content -Raw -LiteralPath "$sdk\include\vise_natives.hpp"
    $source=Get-Content -Raw -LiteralPath src/plugin.cpp
    if($source -match 'SendInput|keybd_event|mouse_event'){throw 'Synthetic input is not allowed in RadioInput'}
    $used=[regex]::Matches($source,'[A-Z]+::[A-Z_0-9]{5,}') | ForEach-Object Value | Sort-Object -Unique
    if($map.build -ne '1.0.2.1' -or $used.Count -lt 10){throw 'Wrong native profile'}
    foreach($name in $used){
        $entry=@($map.natives | Where-Object name -eq $name)
        if($entry.Count -ne 1 -or !$catalog.Contains("$(($name -split '::')[1]) = $($entry[0].hash)ULL;")){throw "Missing native $name"}
    }
    "PASS $($used.Count) native names and hashes"
    & $zig @opts -shared src/plugin.cpp -o build/RadioInput.dll
    if($LASTEXITCODE){throw 'ASI build failed'}
    Copy-Item -LiteralPath build/RadioInput.dll -Destination build/RadioInput.asi
    Copy-Item -LiteralPath "$runtime\bindings.ini" -Destination build/bindings.ini
    foreach($name in 'input','integration'){
        & $zig @opts -UNDEBUG "tests/$name.cpp" -o "build/$name.exe"
        if($LASTEXITCODE){throw "Failed to compile $name"}
        Push-Location build
        try {
            & ".\$name.exe"
            if($LASTEXITCODE){throw "Failed $name"}
        } finally {Pop-Location}
    }
    New-Item -ItemType Directory -Force -Path dist | Out-Null
    Copy-Item -LiteralPath build/RadioInput.asi -Destination dist/RadioInput.asi
    Get-FileHash -LiteralPath dist/RadioInput.asi | Format-List Path,Hash
} finally {
    $env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR=$previous
    Pop-Location
}
}
