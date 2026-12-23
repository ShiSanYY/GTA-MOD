#requires -Version 7.3
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\StoryExtensions'){throw 'Workspace changed'}
Set-Location -LiteralPath $PSScriptRoot
$env:TEMP=$env:TMP="$PSScriptRoot\build\tmp"
$env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\build\zig"
$env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\build\local"
$env:PYTHONDONTWRITEBYTECODE='1'
$zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe"
$flags=@('c++','-std=c++20','-O2','-fms-extensions','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN','-IE:/GTA/ModsDev/_tools/VISE-offline-0.9.5/include','-Isrc/up198/breach','-Wall','-Wextra')
New-Item -ItemType Directory -Force build\tmp,build\breach |Out-Null
& $zig @flags -shared src/up198/breach/plugin.cpp -o build/breach/DoorBreach.dll
if($LASTEXITCODE){throw 'Compilation failed'}
& $zig @flags tests/breach.cpp -o build/breach/verify.exe
if($LASTEXITCODE){throw 'Test build failed'}
& .\build\breach\verify.exe
if($LASTEXITCODE){throw 'Scenario verification failed'}
python -B tests/verify-breach.py
if($LASTEXITCODE){throw 'Compatibility check failed'}
& $zig @flags tests/door-host.cpp -o build/breach/host.exe
if($LASTEXITCODE){throw 'Host build failed'}
& .\build\breach\host.exe "$PSScriptRoot\build\breach\DoorBreach.dll"
if($LASTEXITCODE){throw 'Host test failed'}
