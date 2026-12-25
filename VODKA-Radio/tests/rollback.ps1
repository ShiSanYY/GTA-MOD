#requires -Version 7
# SPDX-License-Identifier: GPL-3.0-only
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$fixture="$root\build\switch-test"
$original='E:\GTA\VODKA\mods\RadioWheel.dll'
if(!(Test-Path -LiteralPath $original)){$original='E:\GTA\GTA6-UserData\Backups\RadioInput-0.2.0\RadioWheel.dll'}
if((Get-FileHash -LiteralPath $original).Hash -ne '3919E3E51D8825768C83A864D102AFF19A72407072C2FD973CA77B81F38523AB'){throw 'Unexpected legacy file'}
if(Test-Path -LiteralPath $fixture){throw 'Unexpected previous fixture'}
$null=New-Item -ItemType Directory "$fixture\mods","$fixture\plugins","$fixture\backups"
$old="$fixture\mods\RadioWheel.dll"
$new="$fixture\plugins\RadioInput.asi"
Copy-Item -LiteralPath $original -Destination $old
$expected=(Get-FileHash -LiteralPath $old).Hash
function Invoke-Fixture([string]$Operation){
    & "$root\manage.ps1" -Action $Operation -Fixture
}
Invoke-Fixture Check
$notesFolder="$fixture\backups\RadioInput-0.2.0"
$null=New-Item -ItemType Directory $notesFolder
'original usage' | Out-File -LiteralPath "$notesFolder\使用说明.txt" -NoClobber
Invoke-Fixture Install
if((Test-Path -LiteralPath $old) -or !(Test-Path -LiteralPath $new)){throw 'Duplicate plugin or missing test plugin'}
Invoke-Fixture Check
[IO.File]::AppendAllText($new,'test')
$refused=$false
try {Invoke-Fixture Restore} catch {if($_.Exception.Message -match 'changed new plugin'){$refused=$true}else{throw}}
if(!$refused -or !(Test-Path -LiteralPath $new)){throw 'Changed plugin not protected'}
Copy-Item -LiteralPath "$root\dist\RadioInput.asi" -Destination $new
Invoke-Fixture Restore
if((Test-Path -LiteralPath $new) -or (Get-FileHash -LiteralPath $old).Hash -ne $expected){throw 'Restore mismatch'}
Invoke-Fixture Check
if((Get-Content -LiteralPath "$notesFolder\使用说明.txt") -ne 'original usage'){throw 'Changed notes'}
Remove-Item -LiteralPath "$notesFolder\使用说明.txt"
[IO.Directory]::Delete($notesFolder,$false)
Remove-Item -LiteralPath $old
foreach($folder in "$fixture\mods","$fixture\plugins","$fixture\backups",$fixture){
    [IO.Directory]::Delete($folder,$false)
}
'PASS isolated install, changed file rejection and exact restore'
