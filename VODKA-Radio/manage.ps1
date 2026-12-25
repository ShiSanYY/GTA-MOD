#requires -Version 7
# SPDX-License-Identifier: GPL-3.0-only
param([ValidateSet('Check','Install','Restore')][string]$Action='Check',[switch]$Fixture)
$ErrorActionPreference='Stop'
$oldHash='3919E3E51D8825768C83A864D102AFF19A72407072C2FD973CA77B81F38523AB'
$newHash='6A33BA8C1C64DD4D2F29F47232E6345DC145A83C2D2E1C6AE55AE244A56D400D'
function Assert-RadioPath([string]$Path){
    $current=[IO.Path]::GetFullPath($Path)
    while($current){
        if((Test-Path -LiteralPath $current) -and ((Get-Item -Force -LiteralPath $current).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Linked path $current"}
        $current=[IO.Path]::GetDirectoryName($current)
    }
}
function Get-RadioHash([string]$Path){
    Assert-RadioPath $Path
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}
$runtime='E:\GTA\VODKA'
$backups='E:\GTA\GTA6-UserData\Backups'
if($Fixture){
    $runtime="$PSScriptRoot\build\switch-test"
    $backups="$runtime\backups"
}else{
    $config=Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw | ConvertFrom-Json
    if($config.paths.larpExe -ne "$runtime\vodka.exe" -or $config.paths.gameDir -ne 'E:\GTA\GTA6-UserData\Game-Plugins'){throw 'Runtime changed'}
    if($Action -ne 'Check' -and (Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue)){throw 'Exit the game before switching'}
    if($Action -ne 'Restore'){
        $expected=@{
            'vodka.exe'='286FD48DE30C2EE1638CFD88CF37002E3E44A0B69317090CFB2F46845283426D'
            'vise_core.dll'='E6BE3DD322D589592863E6FE5FC70BD42A1553FD83CB18DC6ECC103776349CF3'
            'bindings.ini'='7DEFE821D891D30BDF7636E00C9F6E5485AEACA535AA03E823E1A21291A28247'
        }
        foreach($name in $expected.Keys){
            if((Get-RadioHash "$runtime\$name") -ne $expected[$name]){throw "Review changed $name"}
        }
        if(!(Select-String -LiteralPath "$runtime\vise.log" -SimpleMatch "matched target image: build='1.0.2.1'")){throw 'Target unknown'}
    }
}
$old="$runtime\mods\RadioWheel.dll"
$new="$runtime\plugins\RadioInput.asi"
$source="$PSScriptRoot\dist\RadioInput.asi"
$backup="$backups\RadioInput-0.2.0"
$saved="$backup\RadioWheel.dll"
$record="$backup\deployment.json"
foreach($path in $old,$new,$saved,$record){Assert-RadioPath $path}
if(!(Test-Path -LiteralPath $new)){
    if((Get-RadioHash $old) -ne $oldHash){throw 'Review changed old plugin'}
    if($Action -eq 'Check'){'Original RadioWheel verified';return}
    if($Action -ne 'Install'){throw 'No candidate installed'}
    if((Get-RadioHash $source) -ne $newHash){throw 'Unverified build'}
    if(Test-Path -LiteralPath "$runtime\plugins\RadioWheel.asi"){throw 'Review other radio plugin'}
    if(Test-Path -LiteralPath $backup){
        # A previous restore leaves the separate usage-note backup intact.
        if(Get-ChildItem -Force -LiteralPath $backup | Where-Object {$_.PSIsContainer -or $_.LinkType -or $_.Name -notin '使用说明.txt','usage.json'}){throw 'Review existing backup'}
    }else{$null=New-Item -ItemType Directory -Path $backup}
    [ordered]@{version='0.2.0';previous='20261223';old=$old;oldHash=$oldHash;new=$new;newHash=$newHash;saved=$saved;date=(Get-Date -Format o)} |
        ConvertTo-Json | Out-File -LiteralPath $record -NoClobber -Encoding utf8
    [IO.File]::Move($old,$saved)
    try {
        if((Get-RadioHash $saved) -ne $oldHash){throw 'Backup mismatch'}
        [IO.File]::Copy($source,$new,$false)
        if((Get-RadioHash $new) -ne $newHash){throw 'Install mismatch'}
    } catch {
        if(!(Test-Path -LiteralPath $new)){[IO.File]::Move($saved,$old)}
        throw
    }
}elseif($Action -eq 'Install'){throw 'Already installed or name conflict'}
if((Get-RadioHash $new) -ne $newHash){throw 'Refusing changed new plugin'}
if((Test-Path -LiteralPath $old) -or (Get-RadioHash $saved) -ne $oldHash){throw 'Duplicate plugin or changed backup'}
$r=Get-Content -Raw -LiteralPath $record | ConvertFrom-Json
if($r.new -ne $new -or $r.old -ne $old -or $r.saved -ne $saved -or $r.oldHash -ne $oldHash -or $r.newHash -ne $newHash){throw 'Changed deployment record'}
if($Action -ne 'Restore'){'RadioInput 0.2.0 and rollback verified';return}
[IO.File]::Move($new,"$backup\RadioInput.asi")
try {[IO.File]::Move($saved,$old)} catch {[IO.File]::Move("$backup\RadioInput.asi",$new);throw}
if((Get-RadioHash $old) -ne $oldHash){throw 'Restore mismatch'}
# dist is disposable after installation. Only remove the exact released binary.
if((Get-RadioHash "$backup\RadioInput.asi") -eq $newHash){
    Remove-Item -LiteralPath "$backup\RadioInput.asi"
    Remove-Item -LiteralPath $record
    if(!(Get-ChildItem -Force -LiteralPath $backup)){[IO.Directory]::Delete($backup,$false)}
}
'Restored original RadioWheel'
