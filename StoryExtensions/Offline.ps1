#requires -Version 7.3
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\StoryExtensions'){throw 'Workspace changed'}
Set-Location $PSScriptRoot
$B="$PSScriptRoot\build"
$env:TEMP=$env:TMP="$B\tmp"
$env:PYTHONUTF8='1'
$env:ZIG_GLOBAL_CACHE_DIR="$B\zig"
$env:ZIG_LOCAL_CACHE_DIR="$B\local"
$zig="E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe"
$trial="$PSScriptRoot\trial-0.1.0"
if(Get-Process vodka -ErrorAction SilentlyContinue|Where-Object {$_.Path -eq "$trial\vodka.exe"}){throw 'Test game is running'}
New-Item -ItemType Directory -Force "$B\tmp" |Out-Null
function Confirm-Success {if($LASTEXITCODE){throw "Failed with exit code $LASTEXITCODE"}}
$bin="E:\GTA\ModsDev\_tools\VISE-offline-0.9.5\bin\vise-mod-test.exe"
python -B tests\verify.py
Confirm-Success
& "$PSScriptRoot\Build-Breach.ps1"
python -B tests/verify-breach.py --installed
Confirm-Success
& "$B\breach\host.exe" "$trial\plugins\DoorBreach.asi"
Confirm-Success
& "$PSScriptRoot\Start-Test.cmd" --check
Confirm-Success

