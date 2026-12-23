#requires -Version 7.3
$ErrorActionPreference='Stop'
$root='E:\GTA\ModsDev\StoryExtensions'
if($PSScriptRoot -ine $root){throw 'Wrong build path'}
Set-Location -LiteralPath $root
$zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe"
$env:ZIG_GLOBAL_CACHE_DIR="$root\build\zig"
$env:ZIG_LOCAL_CACHE_DIR="$root\build\local"
$env:TEMP=$env:TMP="$root\build\tmp"
New-Item 'build\tmp' -ItemType Directory -Force |Out-Null
if((Test-Path "$env:TEMP\ai_test_settings.ini") -or (Get-Item "$env:TEMP").LinkType){throw 'Test scratch occupied'}
$flags=@('c++','-std=c++20','-O2','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN','-fms-extensions','-Isrc/up309/include','-luser32','-lpsapi')
& $zig @flags src/up309/AutoIndicators/test.cpp -o build/indicator-tests.exe
if($LASTEXITCODE){throw 'test build failed'}
& .\build\indicator-tests.exe
if($LASTEXITCODE){throw 'tests failed'}
& $zig @flags -shared src/up309/AutoIndicators/AutoIndicators.cpp -o build/AutoIndicators.dll
if($LASTEXITCODE){throw 'build failed'}
