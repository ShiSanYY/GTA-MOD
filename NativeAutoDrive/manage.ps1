param(
  [ValidateSet('Install','Restore','Test')] [string]$Action='Install',
  [string]$Mods='E:\GTA\VODKA\mods'
)
$ErrorActionPreference='Stop'
if(!$PSBoundParameters.ContainsKey('Mods') -and (Test-Path -LiteralPath 'E:\GTA\VODKA\vise_core.dll')){$Mods='E:\GTA\VODKA\plugins'}
$source=Join-Path $PSScriptRoot 'dist\mods\NativeAutoDrive.asi'
$hash=(Get-FileHash -LiteralPath $source).Hash
$backupDir=Join-Path $PSScriptRoot 'backups'
if($Action -eq 'Test'){
    $Mods=Join-Path $PSScriptRoot ('build\test-'+[guid]::NewGuid().ToString('N')+'\mods')
    $backupDir=Join-Path $Mods 'backups'
    New-Item -ItemType Directory -Path (Join-Path $Mods 'Kerosene') -Force | Out-Null
    [IO.File]::WriteAllBytes((Join-Path $Mods 'Kerosene\settings.ini'),[Text.Encoding]::UTF8.GetBytes("# 测试" + [Environment]::NewLine+"auto_drive_key=Home"+[Environment]::NewLine+"other=1"))
}
$target=Join-Path $Mods 'NativeAutoDrive.asi'
$hookDir=if($Mods -ieq 'E:\GTA\VODKA\plugins'){'E:\GTA\VODKA'}else{$Mods}
$config=Join-Path $Mods 'Kerosene\settings.ini'
$enc=[Text.Encoding]::GetEncoding(28591)
function Assert-GameClosed {
    if($Action -ne 'Test' -and (Get-Process -Name 'vodka','game_scarlett_master' -ErrorAction SilentlyContinue)){
        throw 'Close GTA VI before changing Home. Your game has not been closed.'
    }
}
function Set-DriveBinding([string]$from,[string]$to) {
    $pattern='(?im)^auto_drive_key='+[regex]::Escape($from)+'(?=\r?$)'
    $old=$enc.GetString([IO.File]::ReadAllBytes($config))
    if([regex]::Matches($old,$pattern).Count -ne 1){throw "Expected one auto_drive_key=$from. No replacement made."}
    $new=[regex]::Replace($old,$pattern,'auto_drive_key='+$to)
    if($new -match '(?im)^(?!auto_drive_key=)[^#;\r\n=]+=\s*Home(?:\||\s*$)'){throw 'Another hotkey already uses Home.'}
    New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
    $backup=Join-Path $backupDir ('settings-'+(Get-Date -Format yyyyMMdd-HHmmss-fffffff)+'.ini.bak')
    Assert-GameClosed
    [IO.File]::Copy($config,$backup,$false)
    if($enc.GetString([IO.File]::ReadAllBytes($backup)) -cne $old){throw 'Configuration changed before backup.'}
    $stage=Join-Path $Mods ('NativeAutoDrive-'+[guid]::NewGuid().ToString('N')+'.tmp')
    [IO.File]::WriteAllBytes($stage,$enc.GetBytes($new))
    if($enc.GetString([IO.File]::ReadAllBytes($stage)) -cne $new){throw 'Write check failed.'}
    Assert-GameClosed
    if($enc.GetString([IO.File]::ReadAllBytes($config)) -cne $old){throw 'Concurrent settings change detected.'}
    [IO.File]::Replace($stage,$config,[System.Management.Automation.Language.NullString]::Value)
    if($enc.GetString([IO.File]::ReadAllBytes($config)) -cne $new){throw 'Read-back failed.'}
    Write-Output "Verified auto_drive_key=$to. Backup $backup"
}
function Install-DriveMod {
    Assert-GameClosed
    if($Action -ne 'Test' -and !(Test-Path -LiteralPath (Join-Path $hookDir 'ViceHook.dll'))){throw 'ViceHook is missing.'}
    if(Test-Path -LiteralPath $target){
        if((Get-FileHash -LiteralPath $target).Hash -ne $hash){throw 'Existing ASI differs. Nothing overwritten.'}
    } else {
        if([IO.File]::ReadAllText($config) -notmatch '(?im)^auto_drive_key=Home\r?$'){throw 'Expected Kerosene Home binding.'}
        [IO.File]::Copy($source,$target,$false)
    }
    if((Get-FileHash -LiteralPath $target).Hash -ne $hash){throw 'Plugin hash mismatch.'}
    if([IO.File]::ReadAllText($config) -notmatch '(?im)^auto_drive_key=none\r?$'){Set-DriveBinding Home none}
    Write-Output "Installed $target $hash"
}
function Restore-DriveMod {
    Assert-GameClosed
    if((Get-FileHash -LiteralPath $target).Hash -ne $hash){throw 'Installed ASI differs. Nothing moved.'}
    if([IO.File]::ReadAllText($config) -notmatch '(?im)^auto_drive_key=Home\r?$'){Set-DriveBinding none Home}
    $disabled=Join-Path $Mods ('NativeAutoDrive-'+(Get-Date -Format yyyyMMdd-HHmmss-fffffff)+'.disabled')
    [IO.File]::Move($target,$disabled)
    Write-Output "Restored Kerosene Home. Disabled copy $disabled"
}
switch($Action){
    'Install' {Install-DriveMod}
    'Restore' {Restore-DriveMod}
    'Test' {
        $old=[IO.File]::ReadAllText($config)
        Install-DriveMod
        $bound=[IO.File]::ReadAllText($config)
        if($bound -cne $old.Replace('key=Home','key=none')){throw 'Install diff failed'}
        [IO.File]::AppendAllText($config,'234')
        Restore-DriveMod
        if((Test-Path -LiteralPath $target) -or [IO.File]::ReadAllText($config) -cne ($old+'234')){throw 'Restore diff failed'}
        Write-Output 'PASS: installer round trip preserved unrelated settings.'
    }
}
