#requires -Version 7.3
[CmdletBinding()]
param([switch]$Prepare,[switch]$Play)
$ErrorActionPreference='Stop'
# Isolated ViceHook trials keep using the original loader after the VISE migration.
$legacyRoot='E:\GTA\VODKA'
if(Test-Path -LiteralPath "$legacyRoot\vise_core.dll"){
    $legacyRoot='E:\GTA\GTA6-UserData\Backups\AssassinSystem-0.6.8\original'
    if((Get-FileHash -LiteralPath "$legacyRoot\xinput1_4.dll").Hash -ne '37CB4006C8DE065B70FEA43A271FB85D4350429FF07097E1C6CF35C48C12E563' -or
       (Get-FileHash -LiteralPath "$legacyRoot\mods\ViceHook.dll").Hash -ne '91371D6D298BD7C3AC938353C3D4606E878A4F8BCFA0682FEE470D686CB5CD7F'){throw 'Original ViceHook loader changed'}
}
if($Prepare -and $Play){throw 'Preparation and play are separate actions.'}
function Assert-GameClosed {
    if(Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue){throw '请先退出游戏。'}
}
function Assert-Local([string]$Path,[switch]$Tree) {
    if((Get-Item -LiteralPath $Path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Unexpected link $Path"}
    if($Tree -and (Get-ChildItem -LiteralPath $Path -Force -Attributes ReparsePoint -Recurse | Select-Object -First 1)){throw "Unexpected link under $Path"}
}
function Assert-Same([string]$A,[string]$B){
    if((Get-FileHash -LiteralPath $A).Hash -ne (Get-FileHash -LiteralPath $B).Hash){throw "File mismatch $B"}
}
if($PSScriptRoot -ine 'E:\GTA\ModsDev\StoryExtensions'){throw 'Workspace changed'}
if($Play){Assert-GameClosed}
if(Get-Process vodka -ErrorAction SilentlyContinue|Where-Object {$_.Path -notlike 'E:\GTA\ModsDev\AssassinSystem\runs\*' -and $_.Path -notlike 'E:\GTA\ModsDev\InjuryVisualization\trial-*\*'}){throw 'Formal or current trial is running'}
$cfg=Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw -Encoding utf8 | ConvertFrom-Json
$p=$cfg.paths
$runtime=Split-Path $p.larpExe
$game=Join-Path $p.gameDir 'game_scarlett_master.exe'
$run=Join-Path $PSScriptRoot 'trial-0.1.0'
$cache=Join-Path $PSScriptRoot 'test-cache'
$env:TMP=$env:TEMP="$PSScriptRoot\build\tmp"
$env:PYTHONDONTWRITEBYTECODE='1'
if($p.modsDir -or $p.bindings -ine 'E:\GTA\VODKA\bindings.ini'){throw 'Active MOD configuration changed'}
if((Get-FileHash -LiteralPath $game).Hash -ne 'E95020B2FA4A721DB3DF59FDECF75621730AC559D8835252F6C3B658D5A08993'){throw 'Game build changed'}
Assert-Local $PSScriptRoot
Assert-Local $runtime
Assert-Local "$runtime\mods" -Tree
if(Test-Path -LiteralPath "$runtime\vise_core.dll"){
    Assert-Local "$runtime\plugins" -Tree
    if(Test-Path -LiteralPath "$runtime\vise.log"){Get-Content -LiteralPath "$runtime\vise.log" -First 3}
}else{Get-Content -LiteralPath "$runtime\mods\ViceHook.log" -First 3}

if($p.larpExe -ine 'E:\GTA\VODKA\vodka.exe' -or $p.dataDir -ine 'E:\GTA\VODKA\data' -or
   $p.gameDir -ine 'E:\GTA\GTA6-UserData\Game-Plugins' -or $p.cacheDir -ine 'E:\GTA\VODKA\cache' -or
   !(Test-Path -LiteralPath $game -PathType Leaf)){throw 'Installation changed. Check paths and rebuild.'}
if((Get-FileHash -LiteralPath "$legacyRoot\mods\ViceHook.dll").Hash -ne '91371D6D298BD7C3AC938353C3D4606E878A4F8BCFA0682FEE470D686CB5CD7F'){throw 'ViceHook changed'}
Assert-Local $p.dataDir
$profiles=@(Get-ChildItem -LiteralPath $p.dataDir -Directory -Force | Where-Object { $_.Name -match '^[0-9A-F]{8}$' })
if($profiles.Count -ne 1){throw 'Expected one data profile. Review the test source.'}
$src=$profiles[0].FullName
Assert-Local $src
$trialProfile=Join-Path "$run\data" $profiles[0].Name
$runtimeHash=(Get-FileHash -LiteralPath $p.larpExe).Hash
if($Prepare -or ($Play -and !(Test-Path -LiteralPath $run))){
    if(Test-Path -LiteralPath $run){throw 'Test already exists. Run without -Prepare to verify.'}
    if(!(Test-Path -LiteralPath "$cache\runtime.sha256")){
        if(!(Test-Path -LiteralPath $cache)){New-Item -ItemType Directory -Path $cache | Out-Null}
        Assert-Local $cache -Tree
        $PSNativeCommandUseErrorActionPreference=$false
        foreach($part in 'images'){
            $from=Join-Path $p.cacheDir $part
            Assert-Local $from -Tree
            robocopy.exe $from "$cache\$part" /E /MT:16 /XJ /R:1 /W:1 /NP /NFL /NDL /NJH /NJS
            if($LASTEXITCODE -ge 8){throw "Cache copy failed $part"}
        }
        Set-Content -LiteralPath "$cache\runtime.sha256" -Value $runtimeHash -Encoding ascii
    }
    foreach($part in 'pipelines','shaders'){
        New-Item -ItemType Directory -Force -Path "$cache\$part" |Out-Null
        Get-ChildItem -LiteralPath "$($p.cacheDir)\$part" -File -Filter 'created-*.bin'|ForEach-Object {
            Assert-Local $_.FullName
            Copy-Item -LiteralPath $_.FullName -Destination "$cache\$part"
        }
    }
    New-Item -ItemType Directory -Path $trialProfile,"$run\mods" | Out-Null
    foreach($part in 'saves','storage','settings.ini'){
        $from=Join-Path $src $part
        Assert-Local $from -Tree:([bool](Test-Path -LiteralPath $from -PathType Container))
        Copy-Item -LiteralPath $from -Destination $trialProfile -Recurse
    }
    $rows=foreach($item in Get-ChildItem -LiteralPath $trialProfile -File -Recurse -Force){
        $file=[IO.Path]::GetRelativePath($trialProfile,$item.FullName)
        Assert-Same (Join-Path $src $file) $item.FullName
        [pscustomobject]@{File=$file;SHA256=(Get-FileHash -LiteralPath $item.FullName).Hash}
    }
    $rows | Export-Csv -LiteralPath "$run\source-before.csv" -Encoding utf8
    foreach($part in 'vodka.exe','SDL3.dll','bindings.ini','D3D12','streamline','mfg','dlss','xess','fsr','shader-replace'){
        $from=Join-Path $runtime $part
        Assert-Local $from -Tree:([bool](Test-Path -LiteralPath $from -PathType Container))
        Copy-Item -LiteralPath $from -Destination $run -Recurse
    }
    Push-Location $PSScriptRoot
    try{
        python -B Package.py
        if($LASTEXITCODE){throw 'Packaging failed'}
    }finally{Pop-Location}
}
Assert-Local $run -Tree
Assert-Local $cache -Tree
if((Get-Content -LiteralPath "$cache\runtime.sha256" -Raw).Trim() -ne $runtimeHash){throw 'Test cache runtime mismatch'}
foreach($part in 'vodka.exe','SDL3.dll'){Assert-Same "$runtime\$part" "$run\$part"}
$hashes=Get-Content -Raw -LiteralPath "$run\install.json" | ConvertFrom-Json -AsHashtable
$toggle=@('plugins/AutoIndicators.asi','mods/gore_limit.asi','plugins/DoorBreach.asi')
foreach($key in $hashes.Keys){
    $path=Join-Path $run $key
    if($key -in $toggle -and (Test-Path -LiteralPath "$path.off")){
        if(Test-Path -LiteralPath $path){throw "Duplicate $key"}
        $path+='.off'
    }
    if($key -like 'plugins/Kerosene/*'){continue}
    if($key -like '*.ini' -and $key -notin 'vise.ini','ViceHook.ini'){
        if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing settings $key"}
        continue
    }
    if((Get-FileHash -LiteralPath $path).Hash -ne $hashes[$key]){throw "Changed file $key"}
}
foreach($dir in 'plugins','mods','scripts'){
    foreach($f in Get-ChildItem -LiteralPath "$run\$dir" -Recurse -File -Force){
        $n=[IO.Path]::GetRelativePath($run,$f.FullName).Replace('\','/')
        if($f.Extension -in '.asi','.dll','.lua','.luau' -and !$hashes.Contains($n)){throw "Unknown plugin $n"}
    }
}
if(!(Test-Path -LiteralPath "$trialProfile\saves" -PathType Container)){throw 'Test save directory missing'}
$settings=@{
    LARP_GAME_DIR=$p.gameDir;LARP_DATA_DIR="$run\data";LARP_CACHE_DIR=$cache;LARP_MODS_DIR="$run\mods"
    LARP_NO_MODS='0';LARP_DLSS_PATH="$run\dlss";LARP_FSR_PATH="$run\fsr";LARP_STREAMLINE_DIR="$run\streamline"
    LARP_XESS_PATH="$run\xess";LARP_RESOLUTION=$cfg.launch.resolution;LARP_WEATHER_FIX=([int]$cfg.launch.weatherFix).ToString()
    STORY_EXTENSIONS_TRIAL='isolated-0.1.0'
}
if($cfg.launch.useMfgUnlocker){$settings.LARP_MFG_UNLOCKER="$run\mfg\MFGUnlocker.dll"}
$info=[Diagnostics.ProcessStartInfo]::new("$run\vodka.exe")
$info.WorkingDirectory=$run
$testScratch=Join-Path $run 'temp'
if(!(Test-Path -LiteralPath $testScratch)){New-Item -Path $testScratch -ItemType Directory | Out-Null}
if((Get-Item -LiteralPath $testScratch -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Unexpected link in test temp'}
$info.Environment['TEMP']=$testScratch
$info.Environment['TMP']=$testScratch
$info.UseShellExecute=$false
$info.CreateNoWindow=$true
foreach($key in $settings.Keys){$info.Environment[$key]=$settings[$key]}
$info.RedirectStandardOutput=$true
$info.RedirectStandardError=$true
$info.StandardOutputEncoding=[Text.Encoding]::UTF8
$info.StandardErrorEncoding=[Text.Encoding]::UTF8
$info.ArgumentList.Add('config')
$probe=[Diagnostics.Process]::Start($info)
try {
    $out=$probe.StandardOutput.ReadToEndAsync()
    $err=$probe.StandardError.ReadToEndAsync()
    if(!$probe.WaitForExit(15000) -or $probe.ExitCode -ne 0){throw 'Configuration query failed'}
    $report=$out.Result + [Environment]::NewLine + $err.Result
} finally {$probe.Dispose()}
$expected=@{data_dir="$run\data";cache_dir=$cache;game_dir=$p.gameDir}
foreach($field in $expected.Keys){
    $lines=[regex]::Matches($report,"(?im)^[ \t]*$field[ \t]*:[ \t]*([^\r\n]+)")
    if($lines.Count -ne 1 -or [IO.Path]::GetFullPath($lines[0].Groups[1].Value.Trim()) -ine [IO.Path]::GetFullPath($expected[$field])){throw "Configuration mismatch $field"}
}
if(!$Play){Write-Output 'PASS isolated profile, game, cache and module hashes. Configuration query only.';return}
Assert-GameClosed
$info.ArgumentList.Clear()
foreach($arg in 'run',$game,'--execute','--console',$cfg.launch.console){$info.ArgumentList.Add($arg)}
if($cfg.launch.skipIntro){$info.ArgumentList.Add('--');$info.ArgumentList.Add('-skipToIIS')}
$info.RedirectStandardOutput=$false
$info.RedirectStandardError=$false
$info.StandardOutputEncoding=$null
$info.StandardErrorEncoding=$null
$gameProcess=[Diagnostics.Process]::Start($info)
Write-Output "Story extensions trial PID $($gameProcess.Id)"
$gameProcess.Dispose()
