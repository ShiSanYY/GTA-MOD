#requires -Version 7.3
[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('Test','Install','Verify','Rollback')][string]$Action)
$ErrorActionPreference='Stop'
$runtime='E:\GTA\VODKA'
$root='E:\GTA\ModsDev\InjuryVisualization'
$backup='E:\GTA\GTA6-UserData\Backups\InjuryVisualization-0.3.1'
$previous='E:\GTA\GTA6-UserData\Backups\Uninstall-5mods-20261223\VODKA\plugins\InjuryVisualization.asi'
$cfg="$env:APPDATA\app.skuza.vodka\launcher-config.json"
$paths=(Get-Content -LiteralPath $cfg -Raw -Encoding utf8|ConvertFrom-Json).paths
if($PSScriptRoot -ine $root -or $paths.larpExe -ine "$runtime\vodka.exe" -or
   $paths.gameDir -ine 'E:\GTA\GTA6-UserData\Game-Plugins' -or $paths.dataDir -ine "$runtime\data" -or
   $paths.cacheDir -ine "$runtime\cache"){throw 'Verify the current installation first'}
$binary="$root\build\InjuryVisualization.dll"
$target="$runtime\plugins\InjuryVisualization.asi"
$prior='1678D68C454A67822950BBBC467A097F1CCE866B9E106EDF1959F10FEA41435B'
$expected='179342E32F80C19CBFEF702820BE4DEF6C2759E054F323D6EDB5585BB4B0CC3B'
function Assert-LocalPath([string]$Path){
    if((Resolve-Path -LiteralPath $Path).Path -ine $Path -or (Get-Item -LiteralPath $Path -Force).LinkType){throw "Unexpected link $Path"}
}
function Assert-NoGame {
    if(Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue){throw 'Game still running'}
}
function Assert-Hash([string]$Path,[string]$Hash){
    Assert-LocalPath $Path
    if((Get-FileHash -LiteralPath $Path).Hash -ne $Hash){throw "Hash mismatch $Path"}
}
function Get-ProtectedDigest {
    $items=@("$runtime\vodka.exe","$runtime\vise_core.dll","$runtime\ViceHook.dll",$cfg,"$($paths.gameDir)\data.rpf")
    $items+=(Get-ChildItem -LiteralPath $runtime -Filter '*.ini' -File -Force).FullName
    foreach($section in 'plugins','scripts','mods','data'){
        $dir=Join-Path $runtime $section
        Assert-LocalPath $dir
        if(Get-ChildItem -LiteralPath $dir -Attributes ReparsePoint -Recurse -Force){throw "Unexpected link in $dir"}
        $items+=(Get-ChildItem -LiteralPath $dir -File -Force -Recurse).FullName
    }
    foreach($file in $items|Sort-Object -Unique){
        if($file -ine $target){"$((Get-FileHash -LiteralPath $file).Hash) $file"}
    }
}
function Set-VerifiedPlugin($source,$from,$to) {
    Assert-Hash $source $to
    Assert-Hash $target $from
    $stage=Join-Path (Split-Path $target) ('injury-'+[guid]::NewGuid().ToString('N')+'.stage')
    [IO.File]::Copy($source,$stage,$false)
    try {
        Assert-Hash $stage $to
        Assert-Hash $target $from
        if($Action -ne 'Test'){Assert-NoGame}
        [IO.File]::Move($stage,$target,$true)
        Assert-Hash $target $to
    } finally {
        if(Test-Path -LiteralPath $stage){Assert-Hash $stage $to;Remove-Item -LiteralPath $stage}
    }
}
foreach($dir in 'E:\GTA','E:\GTA\ModsDev',$root,$runtime,"$runtime\plugins",'E:\GTA\GTA6-UserData','E:\GTA\GTA6-UserData\Backups'){Assert-LocalPath $dir}
Assert-Hash $previous $prior
if($Action -eq 'Test'){
    Assert-LocalPath "$root\build"
    $target="$root\build\install-test.asi"
    if(!(Get-Command Out-File).Parameters.ContainsKey("NoClobber")){throw "Missing backup protection"}
    [IO.File]::Copy($previous,$target,$false)
    Set-VerifiedPlugin $binary $prior $expected
    $rejected=$false
    try {Set-VerifiedPlugin $binary $prior $expected} catch {$rejected=$true}
    if(!$rejected){throw 'Overwrite protection failed'}
    Set-VerifiedPlugin $previous $expected $prior
    [IO.File]::WriteAllText($target,'changed')
    $rejected=$false
    try {Set-VerifiedPlugin $previous $expected $prior} catch {$rejected=$true}
    if(!$rejected -or [IO.File]::ReadAllText($target) -ne 'changed'){throw 'Rollback protection failed'}
    Remove-Item -LiteralPath "$root\build\install-test.asi"
    'PASS isolated install, refusal to overwrite, rollback and later edits protected'
    return
}
if($Action -ne 'Verify'){Assert-NoGame}
$record="$backup\deployment.json"
if($Action -eq 'Rollback'){
    Assert-LocalPath $backup
    Assert-LocalPath $record
    $old=Get-Content -LiteralPath $record -Raw|ConvertFrom-Json
    if($old.path -ine $target -or $old.sha256 -ne $expected -or $old.previous -ne $prior){throw 'Unknown deployment'}
    Set-VerifiedPlugin $previous $expected $prior
    'PASS restored InjuryVisualization 0.3.0'
    return
}
Assert-Hash "$runtime\ViceHook.dll" '4DCA0B91E0B6816043AE2F21292849BA566F6AFBCFDD2FFD352B56145A00DE35'
Assert-Hash "$runtime\vise_core.dll" 'E6BE3DD322D589592863E6FE5FC70BD42A1553FD83CB18DC6ECC103776349CF3'
Assert-Hash "$runtime\vodka.exe" 'B9DF5FB8354F0C940C2549E86C330996F026F0B571927F3E58C8B7A2148AA346'
if($Action -eq 'Install'){
    Assert-LocalPath "$root\build"
    Assert-Hash $binary $expected
    Assert-Hash $target $prior
    foreach($dir in "$runtime\plugins","$runtime\mods","$runtime\scripts"){
        if(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter '*InjuryVisualization*'|Where-Object FullName -ne $target){throw 'Review other plugin copies'}
    }
    $before=@(Get-ProtectedDigest)
    if(!(Test-Path -LiteralPath $backup)){New-Item -ItemType Directory -Path $backup|Out-Null}
    Assert-LocalPath $backup
    if(Test-Path -LiteralPath $record){
        Assert-LocalPath $record
        $old=Get-Content -LiteralPath $record -Raw|ConvertFrom-Json
        if($old.path -ine $target -or $old.sha256 -ne $expected -or $old.previous -ne $prior){throw 'Review previous record'}
    }else{
        $before|Out-File -LiteralPath "$backup\protected-before.sha256" -NoClobber -Encoding utf8
        [ordered]@{version='0.3.1';path=$target;previous=$prior;previousVersion='0.3.0';restoreFrom=$previous;sha256=$expected;
            installedAt=(Get-Date -Format o);build=1794606036;vise='0.9.5';viceHook='0x1400';
            rollback="$root\manage.ps1 -Action Rollback"}|ConvertTo-Json|Out-File -LiteralPath $record -NoClobber -Encoding utf8
    }
    Assert-NoGame
    Set-VerifiedPlugin $binary $prior $expected
    $after=@(Get-ProtectedDigest)
    if(Compare-Object $before $after){throw 'Protected files changed. Review before continuing.'}
    "PASS $($before.Count) protected files unchanged"
}
Assert-LocalPath $backup
Assert-LocalPath $record
$current=Get-Content -LiteralPath $record -Raw|ConvertFrom-Json
if($current.path -ine $target -or $current.sha256 -ne $expected -or $current.version -ne '0.3.1' -or $current.previous -ne $prior -or $current.restoreFrom -ne $previous){throw 'Deployment record mismatch'}
Assert-Hash $target $expected
"PASS $target $expected"
