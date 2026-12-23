param(
    [Parameter(Mandatory)][ValidateSet('Install','Restore','Check')][string]$Action,
    [string]$Archive
)
$ErrorActionPreference = 'Stop'
$root = 'E:\GTA\GTA6-UserData\Game-Plugins'
$mods = 'E:\GTA\VODKA\mods'
if(Test-Path -LiteralPath 'E:\GTA\VODKA\vise_core.dll'){$mods='E:\GTA\VODKA\plugins'}
$backups = 'E:\GTA\GTA6-UserData\Backups\BlackGear-0.4.0'
$base = 'E5AF629EF458BB7BE55CAE3DC890C69613C8028060AC765D54A4CCD73991640C'
$patched = '494A5DF9E897AD3C73688F6D39F4DA208A0CBE7F04B95EB0786CEF2883287417'
$old = '5351FCE8F7D896BF55CB13057EEE507692C619B652799148DEFF4A4B7F777E65'
$new = '039447A010D9C331A7726B6B1FD305344FCA38F7758B3D15559F60F37B4C5DCA'
$data = Join-Path $root 'data.rpf'
$asi = Join-Path $mods 'BlackGear.asi'
function Test-BlackGearFile([string]$File,[string]$Expected) {
    if ((Get-FileHash -LiteralPath $File).Hash -ne $Expected) {throw "Different build or another mod is present at $File"}
}
function Confirm-BlackGearOffline {
    if (Get-Process -Name vodka -ErrorAction SilentlyContinue) {throw 'Exit VODKA before switching files.'}
}
$config = Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw | ConvertFrom-Json
if ($config.paths.gameDir -ne $root -or $config.paths.larpExe -ne 'E:\GTA\VODKA\vodka.exe') {throw 'Unexpected launcher game folder'}
if ($Action -eq 'Check') {
    Get-FileHash -LiteralPath $data,$asi | Format-List Path,Hash
    return
}
Confirm-BlackGearOffline
if ($Action -eq 'Install') {
    $sources = @($Archive,(Join-Path $PSScriptRoot '..\dist\mods\BlackGear.asi'))
    $before = @($base,$old)
    $after = @($patched,$new)
    $suffix = 'before'
} else {
    $sources = @("$backups\data.rpf.before","$backups\BlackGear.asi.before")
    $before = @($patched,$new)
    $after = @($base,$old)
    $suffix = 'removed'
}
$targets = @($data,$asi)
$stages = @()
$copies = @()
for ($i=0; $i -lt 2; $i++) {
    $stages += "$($targets[$i]).$([guid]::NewGuid().ToString('N')).stage"
    $copies += Join-Path $backups ((Split-Path -Leaf $targets[$i])+'.'+$suffix)
    if (Test-Path -LiteralPath $copies[$i]) {throw "Backup already exists at $($copies[$i])"}
    Test-BlackGearFile $targets[$i] $before[$i]
    Test-BlackGearFile $sources[$i] $after[$i]
}
[void][IO.Directory]::CreateDirectory($backups)
$finished = 0
try {
    for ($i=0; $i -lt 2; $i++) {
        [IO.File]::Copy((Resolve-Path -LiteralPath $sources[$i]).Path,$stages[$i],$false)
        Test-BlackGearFile $stages[$i] $after[$i]
    }
    for ($i=0; $i -lt 2; $i++) {
        Test-BlackGearFile $targets[$i] $before[$i]
        Confirm-BlackGearOffline
        [IO.File]::Replace($stages[$i],$targets[$i],$copies[$i])
        $finished++
        Test-BlackGearFile $copies[$i] $before[$i]
        Test-BlackGearFile $targets[$i] $after[$i]
    }
} catch {
    for ($i=$finished-1; $i -ge 0; $i--) {
        Confirm-BlackGearOffline
        Test-BlackGearFile $copies[$i] $before[$i]
        Test-BlackGearFile $targets[$i] $after[$i]
        [IO.File]::Replace($copies[$i],$targets[$i],$stages[$i])
    }
    throw
}
Get-FileHash -LiteralPath ($targets+$copies) | Format-List Path,Hash
