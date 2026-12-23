#requires -Version 7.3
param([ValidateSet('Check','Install','Restore','Rollback')][string]$Action='Check')
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\AimTuning'){throw 'Unexpected project path'}
$r='E:\GTA\VODKA'
$file="$r\plugins\AimTuning.asi"
$src="$PSScriptRoot\dist\AimTuning.asi"
$prior='25B9424914B3A79ABF78E0D495C13CF10813F80184A7A523B5891D057982A71D'
$backup='E:\GTA\GTA6-UserData\Backups\AimTuning-before-0.1.5'
$sha='56448200FA8801CDFB43615380CAC8E03B480784C119A02622DCCB916D981F4F'
$receipt="$PSScriptRoot\installation.json"
$config=Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw | ConvertFrom-Json
if($config.paths.larpExe -ine "$r\vodka.exe" -or $config.paths.gameDir -ine 'E:\GTA\GTA6-UserData\Game-Plugins'){throw 'Launcher target changed'}
foreach($dir in @('E:\GTA',$r,"$r\plugins",$PSScriptRoot)){
    if((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Unexpected link $dir"}
}
function Confirm-GameClosed {
    foreach($proc in Get-Process -Name vodka,larp,game_scarlett_master -ErrorAction SilentlyContinue){
        # The separate Meditation harness has its own ViceHook and no VISE plugin directory.
        if($proc.Path -match '^E:\\GTA\\ModsDev\\Meditation\\runs\\sleep-[0-9.]+\\vodka\.exe$'){
            $test=Split-Path -LiteralPath $proc.Path
            if(!(Test-Path -LiteralPath "$test\plugins") -and !(Test-Path -LiteralPath "$test\vise_core.dll") -and
               (Test-Path -LiteralPath "$test\mods\ViceHook.dll") -and !(Get-Item -LiteralPath $test).LinkType){
                continue
            }
        }
        throw 'Formal game running or process path unverified'
    }
}
function Confirm-File([string]$p,[string]$hash) {
    $item=Get-Item -LiteralPath $p
    if($item.LinkType -or (Get-FileHash -LiteralPath $p).Hash -ine $hash){throw "Check changed file $p"}
}
function Set-VerifiedVersion($source,$expected,$newHash) {
    Confirm-GameClosed
    Confirm-File $source $newHash
    Confirm-File $file $expected
    $stage="$PSScriptRoot\build\tmp\AimTuning.stage"
    if((Get-Item "$PSScriptRoot\build").LinkType -or (Get-Item "$PSScriptRoot\build\tmp").LinkType){throw 'Unexpected staging link'}
    [IO.File]::Copy($source,$stage,$false)
    Confirm-File $stage $newHash
    Confirm-GameClosed
    Confirm-File $file $expected
    [IO.File]::Move($stage,$file,$true)
    Confirm-File $file $newHash
}
if($Action -eq 'Rollback'){
    Confirm-File "$backup\AimTuning.asi" $prior
    $saved=Get-Content "$backup\installation.json" -Raw | ConvertFrom-Json
    if($saved.sha256 -ine $prior -or $saved.path -ine $file){throw 'Invalid rollback record'}
    Set-VerifiedVersion "$backup\AimTuning.asi" $sha $prior
    Copy-Item -LiteralPath "$backup\installation.json" -Destination $receipt
    'Restored 0.1.4'
    return
}
if($Action -eq 'Restore'){
    Confirm-GameClosed
    $data=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
    if($data.before -ne 'absent' -or $data.path -ine $file -or $data.sha256 -notin @($sha,$prior)){throw 'Review installation record'}
    Confirm-File $file $data.sha256
    Remove-Item -LiteralPath 'E:\GTA\VODKA\plugins\AimTuning.asi'
    if(Test-Path -LiteralPath $file){throw 'Removal failed'}
    'Removed only AimTuning.asi'
    return
}
Confirm-File "$r\vodka.exe" 'b9df5fb8354f0c940c2549e86c330996f026f0b571927f3e58c8b7a2148aa346'
Confirm-File "$r\vise_core.dll" 'e6be3dd322d589592863e6fe5fc70bd42a1553fd83cb18dc6ecc103776349cf3'
$ini=Get-Content -LiteralPath "$r\bindings.ini" -Raw
foreach($pair in 'NativeAim\s*=\s*1','Enabled\s*=\s*1','LT\s*=\s*Mouse2'){
    if($ini -notmatch "(?im)^\s*$pair\s*$"){throw 'Verify native mouse bindings'}
}
if($Action -eq 'Install'){
    Confirm-GameClosed
    Confirm-File $src $sha
    if(Test-Path -LiteralPath $receipt){
        $old=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
        if($old.before -ne 'absent' -or $old.path -ine $file -or $old.sha256 -notin @($prior,$sha)){throw 'Existing receipt differs'}
    }
    if(Test-Path -LiteralPath $file){
        if($old.sha256 -ine $prior){throw 'Unexpected version'}
        Confirm-File "$backup\AimTuning.asi" $prior
        Confirm-File $receipt (Get-FileHash "$backup\installation.json").Hash
        Set-VerifiedVersion $src $prior $sha
    } else {
        Confirm-GameClosed
        [IO.File]::Copy($src,$file,$false)
        Confirm-File $file $sha
    }
    [ordered]@{version='0.1.5';path=$file;before='absent';sha256=$sha;installed=(Get-Date -Format o);
        bindings=(Get-FileHash "$r\bindings.ini").Hash;previous=$backup;rollback='manage.ps1 Rollback'} |
        ConvertTo-Json | Set-Content -LiteralPath $receipt -Encoding utf8
}
$data=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
if($data.sha256 -notin @($sha,$prior) -or $data.path -ine $file){throw 'Unexpected receipt'}
Confirm-File $file $data.sha256
"PASS $($data.version) installed $file"
$log=Get-Item -LiteralPath "$r\vise.log" -ErrorAction SilentlyContinue
if(!$log -or $log.LastWriteTime -lt (Get-Item -LiteralPath $file).CreationTime){
    'PENDING formal launch'
} else {
    $last=((Get-Content -LiteralPath $log.FullName -Raw) -split 'vise_core bootstrap started')[-1]
    $lines=$last -split "\r?\n" | Where-Object {$_ -match 'AimTuning'}
    if($last.Contains("[AimTuning] $($data.version) ready")){$lines | Select-Object -Last 12}else{'No matching startup record for this version'}
}
