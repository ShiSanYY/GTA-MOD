#requires -Version 7.3
param([Parameter(Mandatory)][ValidateSet('56','198','309')][string]$Id,
      [Parameter(Mandatory)][ValidateSet('on','off')][string]$State)
$ErrorActionPreference='Stop'
if($PSScriptRoot -ine 'E:\GTA\ModsDev\StoryExtensions'){throw 'Path changed'}
$r=Join-Path $PSScriptRoot 'trial-0.1.0'
if(Get-Process vodka -ErrorAction SilentlyContinue|Where-Object {$_.Path -eq "$r\vodka.exe" -or !$_.Path}){throw '请先退出综合测试游戏。'}
if((Get-Item $r).LinkType -or (Get-ChildItem $r -Attributes ReparsePoint -Force -Recurse)){throw 'Unexpected link'}
$reg=Get-Content -Raw -LiteralPath "$PSScriptRoot\sources.json"|ConvertFrom-Json -AsHashtable
$name=$reg.mods[$Id].entry
$hashes=Get-Content -Raw -LiteralPath "$r\install.json"|ConvertFrom-Json -AsHashtable
if(!$hashes.ContainsKey($name) -or $name -notmatch '^(plugins|mods|scripts)/[\w-]+\.(asi|luau)$'){throw 'Invalid entry'}
$on=Join-Path $r $name
$off=$on+'.off'
if((Test-Path -LiteralPath $on) -eq (Test-Path -LiteralPath $off)){throw 'Missing or duplicated entry'}
$old=if(Test-Path -LiteralPath $on){$on}else{$off}
$new=if($State -eq 'on'){$on}else{$off}
if((Get-FileHash -LiteralPath $old).Hash -ne $hashes[$name]){throw 'Plugin has local changes'}
if($old -ne $new){Rename-Item -LiteralPath $old -NewName (Split-Path -Leaf $new)}
if((Get-FileHash -LiteralPath $new).Hash -ne $hashes[$name]){throw 'Verification failed'}
"up$Id $State $new"
