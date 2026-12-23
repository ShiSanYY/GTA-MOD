#requires -Version 7.3
# Read only official pinned files. Never execute an installer or migrate any mods.
param([string]$Runner="$PSScriptRoot\..\build\Runner-Bundle.zip",
      [string]$Developer="$PSScriptRoot\..\build\Developer-SDK.zip")
$ErrorActionPreference='Stop'
$tools='E:\GTA\ModsDev\_tools'
function Import-PinnedBundle($archive,$expected,$prefix,$folder,$entries){
    if((Get-FileHash -LiteralPath $archive).Hash -ne $expected){throw "Release hash mismatch $archive"}
    $root=Join-Path $tools $folder
    $z=[IO.Compression.ZipFile]::OpenRead($archive)
    try{
        foreach($name in $entries){
            $entry=$z.GetEntry("$prefix/$name")
            if(!$entry){throw "Missing $name"}
            $path=Join-Path $root ($name.Replace('scripts/lib/','lib/'))
            $null=New-Item -ItemType Directory -Path (Split-Path $path) -Force
            if(!(Test-Path -LiteralPath $path)){
                [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$path)
            }
            $s=$entry.Open()
            try{if((Get-FileHash -InputStream $s).Hash -ne (Get-FileHash -LiteralPath $path).Hash){throw "Changed $path"}}
            finally{$s.Dispose()}
        }
    }finally{$z.Dispose()}
    "Verified $folder ($($entries.Count) files)"
}
Import-PinnedBundle $Runner '22237d6acde43eb4e04fc2fcad8d23ce2191569620d764fead37f52ffe84a0b9' 'VISE-Runner-Bundle-0.9.1-windows-x64' 'VISE-runtime-0.9.1' @(
    'xinput1_4.dll','vise_core.dll','plugins/vise-luau.asi','profiles/1.0.2.1.json',
    'profiles/natives.1.0.2.1.json','licenses/VISE.txt','licenses/Luau.txt')
Import-PinnedBundle $Developer '5412384cb9d5873837d8aa7b6e533c3eb73e2d8c6ee9ea43adc5b8ba2566965a' 'VISE-Offline-Luau-0.1.0-windows-x64' 'VISE-offline-0.9.1' @(
    'bin/vise-mod-test.exe','bin/vise-luau.asi','scripts/lib/vise_test.luau',
    'licenses/VISE.txt','licenses/Luau.txt','README.md')
