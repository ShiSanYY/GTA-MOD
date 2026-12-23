#requires -Version 7.3
# Default is read-only. Preserve current Kerosene and ViceHook settings and all player data.
param([switch]$Apply)
$ErrorActionPreference='Stop'
$v='E:\GTA\VODKA'
$b='E:\GTA\GTA6-UserData\Backups\AssassinSystem-0.6.8'
$stage="$b\rollback-stage"
function Assert-WumingHash($path,$expected){
    if((Get-FileHash -LiteralPath $path).Hash -ne $expected){throw "Changed file $path. Review before restoring."}
}
function Assert-WumingLocal($path){
    $item=Get-Item -LiteralPath $path -Force
    if($item.FullName -ine $path -or $item.LinkType -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Linked path $path"}
}
function Assert-WumingClosed {
    if(Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue){throw 'Close the game before applying a rollback.'}
}
$cfg=(Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw|ConvertFrom-Json).paths
if($cfg.larpExe -ine "$v\vodka.exe" -or $cfg.modsDir){throw 'Launcher path changed'}
foreach($d in 'E:\GTA','E:\GTA\GTA6-UserData','E:\GTA\GTA6-UserData\Backups',$v,$b,"$b\original","$b\original\mods"){Assert-WumingLocal $d}
foreach($dir in 'mods','plugins','scripts','licenses','profiles'){
    Assert-WumingLocal "$v\$dir"
    if(Get-ChildItem -LiteralPath "$v\$dir" -Recurse -Force -Attributes ReparsePoint){throw "Linked paths under $dir"}
}
if(Test-Path -LiteralPath $stage){throw 'Review unfinished rollback-stage'}
Assert-WumingHash "$b\migration.json" '8FF749F963D3B0A8088C7C1AFF6DA47E6AD8BB69C29A20107EF214E67B0EED89'
Assert-WumingHash "$b\release.json" 'E58E07054C17ADC1640E982B51B5A21B1D13165A8EB4E8F58A8876852044D760'
$m=Get-Content -LiteralPath "$b\migration.json" -Raw|ConvertFrom-Json -AsHashtable
$files=(Get-Content -LiteralPath "$b\release.json" -Raw|ConvertFrom-Json -AsHashtable).files
foreach($n in $m.original.Keys){Assert-WumingLocal "$b\original\$n";Assert-WumingHash "$b\original\$n" $m.original[$n]}
foreach($n in $files.Keys){Assert-WumingLocal "$v\$n";Assert-WumingHash "$v\$n" $files[$n]}
foreach($n in $m.moves.Keys){
    $now=$m.moves[$n]
    Assert-WumingLocal "$v\$now"
    if($n.EndsWith('.asi')){Assert-WumingHash "$v\$now" $m.before[$n]}
    if(Test-Path -LiteralPath "$v\$n"){throw "Destination occupied $n"}
}
if(Test-Path -LiteralPath "$v\mods\ViceHook.dll"){throw 'Another ViceHook installation found'}
foreach($f in Get-ChildItem -LiteralPath "$v\plugins","$v\scripts","$v\mods" -File -Force -Recurse){
    $rel=[IO.Path]::GetRelativePath($v,$f.FullName)
    if($rel -like 'scripts\.data\*' -or $rel -like 'plugins\Kerosene\*'){continue}
    if(($f.Extension -in '.asi','.luau','.lua' -or ($rel -like 'plugins\*' -and $f.Extension -eq '.dll')) -and !$files.Contains($rel) -and $rel -notin $m.moves.Values){throw "Review new dependency $rel"}
}
if(!$Apply){'PASS rollback preflight. Nothing changed.';return}
Assert-WumingClosed
$staged=[Collections.Generic.List[string]]::new()
$moved=[Collections.Generic.List[string]]::new()
$restored=[Collections.Generic.List[string]]::new()
$null=New-Item -ItemType Directory -Path $stage
try{
    foreach($n in $files.Keys){
        Assert-WumingHash "$v\$n" $files[$n]
        [IO.File]::Move("$v\$n","$stage\$($n.Replace('\','__'))")
        $staged.Add($n)
    }
    foreach($n in $m.moves.Keys){
        $src=[IO.Path]::GetFullPath("$v\$($m.moves[$n])")
        $dst=[IO.Path]::GetFullPath("$v\$n")
        if(!$src.StartsWith("$v\") -or !$dst.StartsWith("$v\mods\") -or (Test-Path -LiteralPath $dst)){throw "Bad move $n"}
        Move-Item -LiteralPath $src -Destination $dst
        $moved.Add($n)
    }
    foreach($n in 'mods\ViceHook.dll','xinput1_4.dll'){
        [IO.File]::Copy("$b\original\$n","$v\$n",$false)
        $restored.Add($n)
        Assert-WumingHash "$v\$n" $m.original[$n]
    }
    foreach($n in $m.moves.Keys){Assert-WumingLocal "$v\$n"}
}catch{
    Assert-WumingClosed
    foreach($n in $restored){Assert-WumingHash "$v\$n" $m.original[$n];Remove-Item -LiteralPath "$v\$n"}
    foreach($n in $moved){Move-Item -LiteralPath "$v\$n" -Destination "$v\$($m.moves[$n])"}
    foreach($n in $staged){[IO.File]::Move("$stage\$($n.Replace('\','__'))","$v\$n")}
    [IO.Directory]::Delete($stage,$false)
    throw
}
foreach($n in $staged){
    $file="$stage\$($n.Replace('\','__'))"
    Assert-WumingHash $file $files[$n]
    Remove-Item -LiteralPath $file
}
[IO.Directory]::Delete($stage,$false)
'Original ViceHook loader and ASI paths restored. User settings and saves retained.'
