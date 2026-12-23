#requires -Version 7.3
# Only for an explicitly named, newly prepared isolated phone run.
param([Parameter(Mandatory)][ValidateSet('FixedOrder','Default')][string]$Mode,
      [Parameter(Mandatory)][ValidatePattern('^phone-[0-9]{8}-[0-9]{6}-[0-9]{3}$')][string]$Prepared)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$run=Join-Path "$root\runs" $Prepared
. "$PSScriptRoot\AppTrial.ps1"
$gameDir=(Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw|ConvertFrom-Json).paths.gameDir
$game=Join-Path $gameDir 'game_scarlett_master.exe'
if(Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue){throw 'Close the test before switching modes'}
foreach($dir in $root,"$root\runs",$run){
    if((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint){throw $dir}
}
Test-WumingTrial $run $game
$name='scripts\lib\wuming_rules.luau'
$target=Join-Path $run $name
$manifest=Join-Path $run 'app-files.csv'
foreach($path in $target,$manifest){
    if((Get-Item -LiteralPath $path).LinkType){throw "Unexpected link $path"}
}
$rows=Import-Csv -LiteralPath $manifest
$release=[IO.File]::ReadAllText("$root\dist\$name")
$trial=$release.Replace('local OFFER_LIMIT=2','local OFFER_LIMIT=2 -- isolated phone test only').Replace(
    'table.remove(pool,random(1,#pool))','table.remove(pool,1)').Replace(
    '-- Draw uniformly by category, independent of how many files it has.','-- Offer every available category once in catalog order.')
if(!$trial.Contains('local OFFER_LIMIT=2 -- isolated') -or !$trial.Contains('choices[i]=table.remove(pool,1)')){throw 'Check updated offer rules'}
$before=[IO.File]::ReadAllText($target)
if($before -cne $release -and $before -cne $trial){throw 'Trial has unrelated changes'}
$desired=if($Mode -eq 'FixedOrder'){$trial}else{$release}
if($before -cne $desired){
    $oldManifest=[IO.File]::ReadAllBytes($manifest)
    $oldScript=[IO.File]::ReadAllBytes($target)
    try{
        [IO.File]::WriteAllText($target,$desired,[Text.UTF8Encoding]::new($false))
        ($rows|Where-Object File -eq $name).SHA256=(Get-FileHash -LiteralPath $target).Hash
        $rows|Export-Csv -LiteralPath $manifest
        Test-WumingTrial $run $game
    }catch{
        [IO.File]::WriteAllBytes($target,$oldScript)
        [IO.File]::WriteAllBytes($manifest,$oldManifest)
        throw
    }
}
"PASS isolated menu $Mode $((Get-FileHash -LiteralPath $target).Hash)"
