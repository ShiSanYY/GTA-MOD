param(
    [string]$GameRoot,
    [string]$Mods='E:\GTA\VODKA\mods',
    [string]$OpenRage="E:\GTA\ModsDev\_tools\openrage-0.2.0-windows-x64",
    [string]$Scratch=(Join-Path $PSScriptRoot ('BlackGear-qa-'+[Guid]::NewGuid().ToString('N')))
)
$ErrorActionPreference='Stop'
$cli=Join-Path $OpenRage 'openrage-cli.exe'
# An explicit GameRoot still selects a complete independent installation.
$useOriginals = -not $GameRoot
if($useOriginals){$GameRoot='E:\GTA\GTA6-UserData\Game-Plugins'}
$originals=@{
    'pack/story000/story000.rpf'='E:\GTA\GTA6-UserData\Backups\HauntedRoad-20261220-3cars\original\story000.rpf'
    'packs.rpf'='E:\GTA\GTA6-UserData\Backups\Original-1.0.2.1-CYBERLEEK\packs.rpf'
    'data.rpf'='E:\GTA\GTA6-UserData\Backups\BlackGear-0.4.0\data.rpf.before'
}
function Resolve-BlackGearSource([string]$Name){
    if($useOriginals -and $originals.ContainsKey($Name)){return $originals[$Name]}
    Join-Path $GameRoot $Name
}
$exe=Join-Path $GameRoot 'game_scarlett_master.exe'
New-Item -ItemType Directory -Path $Scratch | Out-Null
Write-Host "Local QA metadata in $Scratch"
function Export-BlackGearTable([string]$GameArchive,[string]$Folder,[string]$Selector,[string]$Name,[string]$Xml){
    $dest=Join-Path $Scratch $Folder
    $path=Resolve-BlackGearSource $GameArchive
    if($Folder -eq 'catalog'){
        & $cli rpf9 extract $path $dest $Selector --exe $exe --decrypt
    } else {
        & $cli rpf9 extract $path $dest --entry $Selector --exe $exe --decrypt
    }
    if($LASTEXITCODE){throw "Could not read $Selector"}
    $file=(Get-ChildItem -LiteralPath $dest -Recurse -File -Filter $Name).FullName
    # XML is only an index for reading. Never rebuild the source archive from this export.
    & $cli meta to-xml $file (Join-Path $Scratch $Xml) --anyway
    if($LASTEXITCODE){throw "Could not export $Name"}
}
Push-Location $PSScriptRoot
try {
    Export-BlackGearTable 'pack/story000/story000.rpf' 'catalog' 'data/itemdatabase/catalog_sp' 'hash_9db3b26141d4e80c' 'catalog.xml'
    Export-BlackGearTable 'packs.rpf' 'definitions' '0xf06b207fe115dd02' 'character_kits_streamed' 'char.xml'
    Export-BlackGearTable 'data.rpf' 'preset' 'data/pedgarmentpresets_v2' 'pedgarmentpresets_v2' 'pedgarmentpresets_v2.xml'
    python -B bags.py $Scratch
    if($LASTEXITCODE){throw 'Bag patch failed'}
    & $cli meta to-xml "$Scratch/preview.psin" "$Scratch/preview.xml" --anyway
    if($LASTEXITCODE){throw 'Independent readback failed'}
    python -B audit.py $Scratch $Mods "$OpenRage/gta6_script_names/natives-gta6-merged.json"
    if($LASTEXITCODE){throw 'Cross-check failed'}
} finally {Pop-Location}
