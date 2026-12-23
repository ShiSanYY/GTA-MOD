#requires -Version 7.3
param([string]$Archive="$PSScriptRoot\..\build\ct9-check.zip")
$ErrorActionPreference='Stop'
# Only the helper in the verified public beta 9 archive. Never run the installer.
$expected='67D52EEBA650BADADA12AA0D2D7E91537A106F0B4238EB7CF801172A03BBD19A'
if((Get-FileHash -LiteralPath $Archive).Hash -ne '29354866943513df5f3ff27ebed1ba3980028e9074696e004863f73c8d92d337'){throw 'Not the verified Contractor beta 9 release'}
$folder='E:\GTA\ModsDev\_tools\PhoneHelper-0.17.3'
$null=New-Item -ItemType Directory -Path $folder -Force
if((Get-Item $folder).LinkType){throw 'Unexpected helper directory link'}
$destination="$folder\drug-inv.asi"
$z=[IO.Compression.ZipFile]::OpenRead($Archive)
try{
    $entry=$z.GetEntry('The Contractor by ZazaTsar/files/plugins/contractor-helper.bin')
    $s=$entry.Open()
    try{if((Get-FileHash -InputStream $s).Hash -ne $expected){throw 'Unexpected plugin'}}finally{$s.Dispose()}
    if(!(Test-Path -LiteralPath $destination)){[IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$destination)}
    if((Get-FileHash -LiteralPath $destination).Hash -ne $expected){throw 'Local helper changed'}
}finally{$z.Dispose()}
