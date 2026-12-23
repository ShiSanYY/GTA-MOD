#requires -Version 7.3
# Read-only checks. Does not start the game or read/write player progress.
param([string]$Folder='E:\GTA\VODKA')
$ErrorActionPreference='Stop'
$env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path "$PSScriptRoot\build\tmp").FullName
. "$PSScriptRoot\tools\AppTrial.ps1"
function Compare-WumingFile([string]$File,[string]$Source){
    if((Get-FileHash -LiteralPath "$Folder\$File").Hash -ne (Get-FileHash -LiteralPath $Source).Hash){throw "Changed file $File"}
}
$manifest=Get-Content -LiteralPath "$PSScriptRoot\research\release.json" -Raw |ConvertFrom-Json -AsHashtable
if($manifest.version -ne '0.6.10' -or $manifest.path -ine [IO.Path]::GetFullPath($Folder)){throw 'Release folder or version mismatch'}
foreach($name in $manifest.files.Keys){
    if([IO.Path]::IsPathRooted($name) -or $name -match '\.\.'){throw 'Invalid manifest path'}
    if((Get-FileHash -LiteralPath "$Folder\$name").Hash -ne $manifest.files[$name]){throw "Installed file changed $name"}
}
foreach($name in Get-AppNames){
    if($name -ne 'vise.ini'){Compare-WumingFile $name "$PSScriptRoot\contract\$name"}
}
Test-PhoneHelper "$Folder\plugins\drug-inv.asi"
$rules=Get-Content -LiteralPath "$Folder\scripts\lib\wuming_rules.luau" -Raw
if(!$rules.Contains('local OFFER_LIMIT=2') -or !$rules.Contains('table.remove(pool,random(1,#pool))') -or $rules.Contains('isolated phone test only')){throw 'Trial offer settings'}
if(!(Select-String -LiteralPath "$Folder\vise.ini" -Pattern '^\s*enable_luau_watch\s*=\s*true\s*$')){throw 'Script discovery off'}
"PASS $($manifest.files.Count) release hashes, phone helper, ordinary hit and outbreak"
$sdk="E:\GTA\ModsDev\_tools\VISE-offline-$($manifest.vise)"
$lib=if(Test-Path -LiteralPath "$sdk\scripts\lib\vise_test.luau"){"$sdk\scripts\lib"}else{"$sdk\lib"}
Compare-WumingFile 'plugins\vise-luau.asi' "$sdk\bin\vise-luau.asi"
& "$sdk\bin\vise-mod-test.exe" "$Folder\scripts" --tests "$PSScriptRoot\tests\contract" --lib $lib --plugin "$sdk\bin\vise-luau.asi" --natives "$Folder\profiles\natives.1.0.2.1.json"
if($LASTEXITCODE){throw 'Offline release tests failed'}
