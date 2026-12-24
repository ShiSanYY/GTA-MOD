#requires -Version 7.3
# Offline check for this installation. Reads files only. Never launches a game.
param([string]$Runtime='E:\GTA\VODKA')
$ErrorActionPreference='Stop'
function Read-CheckSource([string]$File) {
    $path=Join-Path $PSScriptRoot $File
    if(Test-Path -LiteralPath $path -PathType Leaf){return Get-Content -LiteralPath $path -Raw}
    # Only intentionally excluded files may fall back to the index.
    $state=git -C $PSScriptRoot ls-files -t -- $File
    if($LASTEXITCODE -or $state -cne "S $File"){throw "Missing check source $File"}
    $lines=git -C $PSScriptRoot show ":$File"
    if($LASTEXITCODE -or !$lines){throw "Cannot read indexed source $File"}
    return $lines -join [Environment]::NewLine
}
$checks=@{}
$hash=(Get-FileHash -LiteralPath (Join-Path $Runtime 'vodka.exe')).Hash
$stale=foreach($file in 'AimTuning/build.ps1','AimTuning/manage.ps1','DriverWheel/manage.ps1','InjuryVisualization/tests/verify.py','InjuryVisualization/manage.ps1'){
    $text=Read-CheckSource $file
    $checks[$file]=$text
    if($text -notmatch "(?im)^.*vodka\.exe.*$hash"){ $file }
}
if($stale){throw "Review VODKA compatibility before upgrading. Stale checks in $($stale -join ', ')"}
foreach($name in 'AimTuning','DriverWheel'){
    $receipt=Get-Content -LiteralPath "$PSScriptRoot\$name\installation.json" -Raw | ConvertFrom-Json
    $actual=(Get-FileHash -LiteralPath "$Runtime\plugins\$name.asi").Hash
    if($actual -ne $receipt.sha256){throw "Unexpected installed $name"}
    if($name -eq 'AimTuning'){
        # Match the installer pin, never the rollback hash ($prior).
        $pins=[regex]::Matches($checks['AimTuning/manage.ps1'], '(?im)^\$sha\s*=\s*''([0-9a-f]{64})''\s*$')
        if($pins.Count -ne 1 -or $actual -ne $pins[0].Groups[1].Value){
            throw 'AimTuning does not match the reviewed installer build'
        }
    }
}
"PASS VODKA $hash and installed plugin checks. Run individual offline suites for gameplay verification."
