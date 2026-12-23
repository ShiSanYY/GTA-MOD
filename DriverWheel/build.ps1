# PowerShell 7
& {
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
$prior=@($env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR)
try {
$zig='E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe'
$sdk='E:\GTA\ModsDev\_tools\VISE-offline-0.9.5'
$env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path "$PWD\build\tmp").FullName
$env:ZIG_GLOBAL_CACHE_DIR="$PWD\build\global"
$env:ZIG_LOCAL_CACHE_DIR="$PWD\build\local"
$opts=@('c++',"-I$sdk\include",'-std=c++17','-Wall','-Wextra','-Werror','-Os','-s','-fno-exceptions','-fno-rtti')
& $zig @opts -shared src/plugin.cpp -o build/DriverWheel.dll
if($LASTEXITCODE){throw 'ASI build failed'}
& $zig @opts -UNDEBUG tests/integration.cpp -o build/tests.exe
if($LASTEXITCODE){throw 'Test build failed'}
$runtime='E:\GTA\VODKA'
$map=Get-Content -Raw -LiteralPath "$runtime\profiles\natives.1.0.2.1.json"|ConvertFrom-Json
$catalog=Get-Content -Raw -LiteralPath "$sdk\include\vise_natives.hpp"
$source=Get-Content -Raw -LiteralPath src/plugin.cpp
$used=[regex]::Matches($source,'[A-Z]+::[A-Z_]{5,}') | ForEach-Object Value | Sort-Object -Unique
if($map.build -ne '1.0.2.1' -or $used.Count -lt 9){throw 'Wrong native profile'}
foreach($name in $used){
    $match=@($map.natives | Where-Object name -eq $name)
    if($match.Count -ne 1 -or !$catalog.Contains("$(($name -split '::')[1]) = $($match[0].hash)ULL;")){throw "Missing native $name"}
}
"PASS $($used.Count) native names and hashes"
Copy-Item -LiteralPath "$runtime\bindings.ini" -Destination build/bindings.ini
Copy-Item -LiteralPath build/DriverWheel.dll -Destination build/DriverWheel.asi
Push-Location build
try {
    & .\tests.exe
    if($LASTEXITCODE){throw 'Integration tests failed'}
} finally {Pop-Location}
New-Item -ItemType Directory -Force -Path dist | Out-Null
Copy-Item -LiteralPath build/DriverWheel.asi -Destination dist/DriverWheel.asi
Get-FileHash -LiteralPath dist/DriverWheel.asi | Format-List Path,Hash
} finally {
    $env:TEMP,$env:TMP,$env:ZIG_GLOBAL_CACHE_DIR,$env:ZIG_LOCAL_CACHE_DIR=$prior
    Pop-Location
}
}
