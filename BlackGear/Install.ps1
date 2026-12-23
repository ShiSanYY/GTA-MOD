# One-time local upgrade from BlackGear 0.3.0. Uses the existing OpenRage CLI.
param([switch]$Restore)
$ErrorActionPreference = 'Stop'
$change = Join-Path $PSScriptRoot 'tools\switch-version.ps1'
if ($Restore) {
    & $change -Action Restore
    return
}
if (Get-Process -Name vodka -ErrorAction SilentlyContinue) {throw 'Exit VODKA first.'}
$asset = 'E:\GTA\GTA6-UserData\Game-Plugins\data.rpf'
$exe = 'E:\GTA\GTA6-UserData\Game-Plugins\game_scarlett_master.exe'
$cli = "E:\GTA\ModsDev\_tools\openrage-0.2.0-windows-x64\openrage-cli.exe"
$out = Join-Path $PSScriptRoot 'BlackGear-lookup-1219\validated4.rpf'
if (!(Test-Path -LiteralPath $out)) {
    $out = Join-Path $PSScriptRoot ("BlackGear-" + [guid]::NewGuid().ToString('N') + '.rpf')
    python -B "$PSScriptRoot\tools\interaction_bag.py" $cli $exe $asset $out
    if ($LASTEXITCODE) { throw 'Could not prepare the interaction resource.' }
}
& $change -Action Install -Archive $out
