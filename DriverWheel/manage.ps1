param([Parameter(Mandatory)][ValidateSet('Install','Restore','Check')][string]$Action)
$ErrorActionPreference='Stop'
$runtime='E:\GTA\VODKA'
$plugins="$runtime\plugins"
$target="$plugins\DriverWheel.asi"
$source="$PSScriptRoot\dist\DriverWheel.asi"
$record="$PSScriptRoot\installation.json"
$config=Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw|ConvertFrom-Json
if($config.paths.larpExe -ne "$runtime\vodka.exe" -or $config.paths.gameDir -ne 'E:\GTA\GTA6-UserData\Game-Plugins'){throw 'Runtime changed'}
$start=Get-Content -LiteralPath "$runtime\vise.log" -First 10
if(!($start -match "matched target image: build='1.0.2.1'.*image_size=184995840 coff_timestamp=0x6AF783D4")){throw 'Unrecognized game'}
# A finalized install keeps no dist directory. Only Install uses it.
$dirs=@('E:\GTA',$runtime,$plugins,$PSScriptRoot)
if($Action -eq 'Install'){$dirs+="$PSScriptRoot\dist"}
foreach($dir in $dirs){
    $item=Get-Item -LiteralPath $dir -Force
    if(!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Unsafe directory $dir"}
}
function Get-DriverWheelHash([string]$File){
    $item=Get-Item -LiteralPath $File -Force
    if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Link $File"}
    (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash
}
if($Action -ne 'Check' -and (Get-Process -Name vodka,game_scarlett_master -ErrorAction SilentlyContinue)){throw 'Exit game first'}
if($Action -eq 'Install'){
    if((Test-Path -LiteralPath $target) -or (Test-Path -LiteralPath $record)){throw 'Existing install or record, refusing overwrite'}
    $expected=@{
        'vodka.exe'='815B6AB5012F08F1CB6D917CE56204DA7303AA794B2C5EF74B22354AB74ECB87'
        'vise_core.dll'='E6BE3DD322D589592863E6FE5FC70BD42A1553FD83CB18DC6ECC103776349CF3'
        'bindings.ini'='332B9824ADCDA2C838EF58A320AD3344BEBC88247D871A8F5D3E667CF47FF350'
    }
    foreach($name in $expected.Keys){
        if((Get-DriverWheelHash "$runtime\$name") -ne $expected[$name]){throw "Review changed $name"}
    }
    $sha=Get-DriverWheelHash $source
    if($sha -ne '88EE207DFE59BB4CC0ECE9ECF505B375E4CED1532CB1150FE26210648302ADAE'){throw 'Unverified build'}
    $data=[ordered]@{version='0.1.0';path=$target;previous='absent';sha256=$sha;installed=(Get-Date -Format o);dependencies=$expected}
    $data|ConvertTo-Json|Out-File -LiteralPath $record -NoClobber -Encoding utf8
    [IO.File]::Copy($source,$target,$false)
}
$r=Get-Content -LiteralPath $record -Raw|ConvertFrom-Json
if($r.path -ne $target -or $r.previous -ne 'absent' -or (Get-DriverWheelHash $target) -ne $r.sha256){throw 'Missing or changed plugin. Retained.'}
if($Action -eq 'Restore'){
    Remove-Item -LiteralPath $target
    if(Test-Path -LiteralPath $target){throw 'Restore failed'}
    Remove-Item -LiteralPath $record
    'Restored previous state (no DriverWheel)'
}else{
    "Verified $target $($r.sha256)"
}
