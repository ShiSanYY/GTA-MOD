param([string]$Zig = "E:\GTA\ModsDev\_tools\zig-x86_64-windows-0.14.1\zig.exe",
      [string]$Image = "$env:LMB_IMAGE")
if(!$Image){
    $Image='E:\GTA\VODKA\cache\images\larp-image-b99f876b74d4a77f.dll'
}
$ErrorActionPreference='Stop'
$priorTest=$env:MEDITATION_TEST_DIR
$oldGlobal=$env:ZIG_GLOBAL_CACHE_DIR
$oldLocal=$env:ZIG_LOCAL_CACHE_DIR
$env:ZIG_GLOBAL_CACHE_DIR="$PSScriptRoot\dev\zig-global"
$env:ZIG_LOCAL_CACHE_DIR="$PSScriptRoot\dev\zig-local"
Push-Location $PSScriptRoot
$oldGtaTemp=$env:TEMP
$oldGtaTmp=$env:TMP
try {
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build\tmp')).FullName
    if (!(Test-Path -LiteralPath $Zig)) { $Zig = (Get-Command zig -ErrorAction Stop).Source }
    if (!(Test-Path -LiteralPath $Image)) {throw 'Expected cached image not found.'}
    $flags=@('cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-s','-lshell32','-luser32','-lgdi32')
    & $Zig @flags -shared src/meditation.c -o dev/Meditation.dll
    if($LASTEXITCODE){throw 'DLL build failed.'}
    & $Zig @flags -municode dev/test.c -o dev/test.exe
    if($LASTEXITCODE){throw 'Test build failed.'}
    New-Item -ItemType Directory -Path .\dist-0.10.11 -Force | Out-Null
    Copy-Item -LiteralPath .\dev\meditation.ini -Destination .\dist-0.10.11\meditation.ini
    $env:MEDITATION_TEST_DIR = (Resolve-Path .\dev).Path
    & .\dev\test.exe run "$PSScriptRoot\dev\game_scarlett_master.exe" $Image | Tee-Object -FilePath .\dev\results.txt
    if($LASTEXITCODE){throw 'Offline test failed.'}
    & $Zig @flags -municode dev/smoke.c -o dev/smoke.exe
    if($LASTEXITCODE){throw 'Smoke test build failed.'}
    $smoke=Join-Path $env:TEMP ('MeditationSmoke-'+[guid]::NewGuid().ToString('N'))
    New-Item -Path $smoke -ItemType Directory | Out-Null
    Copy-Item -LiteralPath .\dist-0.10.11\meditation.ini -Destination $smoke
    $env:MEDITATION_TEST_DIR=$smoke
    Push-Location $smoke
    try {
        & "$PSScriptRoot\dev\smoke.exe" run "$smoke\game_scarlett_master.exe" "$PSScriptRoot\dev\Meditation.dll" | Tee-Object -Append -FilePath "$PSScriptRoot\dev\results.txt"
        if($LASTEXITCODE){throw 'Windows loader smoke test failed.'}
    } finally {Pop-Location}
    Copy-Item -LiteralPath .\dev\Meditation.dll -Destination .\dist-0.10.11\Meditation.dll
    Get-FileHash .\dist-0.10.11\Meditation.dll | Format-List
} finally {
    $env:TEMP=$oldGtaTemp
    $env:TMP=$oldGtaTmp
    $env:MEDITATION_TEST_DIR=$priorTest
    $env:ZIG_GLOBAL_CACHE_DIR=$oldGlobal
    $env:ZIG_LOCAL_CACHE_DIR=$oldLocal
    Pop-Location
}
