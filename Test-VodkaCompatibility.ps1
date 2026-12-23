#requires -Version 7.3
# Offline check for this installation. Reads files only. Never launches a game.
param([string]$Runtime='E:\GTA\VODKA')
$ErrorActionPreference='Stop'
$hash=(Get-FileHash -LiteralPath (Join-Path $Runtime 'vodka.exe')).Hash
$stale=foreach($file in 'AimTuning/build.ps1','AimTuning/manage.ps1','DriverWheel/manage.ps1','InjuryVisualization/tests/verify.py','InjuryVisualization/manage.ps1'){
    $text=Get-Content -LiteralPath (Join-Path $PSScriptRoot $file) -Raw
    if($text -notmatch "(?im)^.*vodka\.exe.*$hash"){ $file }
}
if($stale){throw "Review VODKA compatibility before upgrading. Stale checks in $($stale -join ', ')"}
foreach($name in 'AimTuning','DriverWheel'){
    $receipt=Get-Content -LiteralPath "$PSScriptRoot\$name\installation.json" -Raw | ConvertFrom-Json
    $actual=(Get-FileHash -LiteralPath "$Runtime\plugins\$name.asi").Hash
    if($actual -ne $receipt.sha256){throw "Unexpected installed $name"}
    if($name -eq 'AimTuning' -and $actual -ne '25B9424914B3A79ABF78E0D495C13CF10813F80184A7A523B5891D057982A71D'){
        throw 'AimTuning has not been verified with this host'
    }
}
"PASS VODKA $hash and installed plugin checks. Run individual offline suites for gameplay verification."
