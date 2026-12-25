param([string]$Sdk='E:\GTA\ModsDev\_tools\VISE-offline-0.9.5',
      [string]$Runtime='E:\GTA\VODKA',[switch]$TestOnly)
$ErrorActionPreference='Stop'
$map=Join-Path $Runtime 'profiles\natives.1.0.2.1.json'
$profile=Get-Content -LiteralPath $map -Raw | ConvertFrom-Json
if ($profile.build -ne '1.0.2.1'){throw 'Unsupported build'}
$files=@('scripts\living-world.luau','scripts\lib\lw_catalog.luau','scripts\lib\lw_session.luau','scripts\lib\lw_hud.luau','scripts\lib\lw_choices.luau')
$oldTemp,$oldTmp=$env:TEMP,$env:TMP
$stage=Join-Path $PSScriptRoot ('check-'+[guid]::NewGuid().ToString('N'))
$kit=Join-Path $Sdk 'scripts\lib'
$created=@()
try {
    $null=New-Item -ItemType Directory -Path "$stage\scripts\lib" -Force
    $env:TEMP=$env:TMP=$stage
    & node "$PSScriptRoot\tests\selector.cjs"
    if($LASTEXITCODE -ne 0){throw 'Offline selector mismatch'}
    foreach($path in $files) {
        $src=Join-Path $PSScriptRoot $path
        if(!(Test-Path -LiteralPath $src)){throw "Missing module $path"}
        $code=Get-Content -LiteralPath $src -Raw
        if($code -match '抽烟|看手机|卷烟|靠车|VEHICLE::|SHAPETEST::|rsp_leancar|lw_hand|World\.publisher'){throw "Retired action or prop integration: $path"}
        if($code -match 'draw_text|list_menu_helpers|prompt_helpers'){throw "Unsupported UI path: $path"}
        foreach($match in [regex]::Matches($code,'"([A-Z]+::[A-Z_0-9]+)"')) {
            $name=$match.Groups[1].Value
            if(!$name.StartsWith('VISE::') -and $name -cnotin $profile.natives.name){throw "Unmapped native $name"}
        }
        Copy-Item -LiteralPath $src -Destination "$stage\$path"
        $created+="$stage\$path"
    }
    $images="$stage\scripts\lib\lw_keys"
    $null=New-Item -ItemType Directory -Path $images
    try {
        & "$PSScriptRoot\render.ps1" -OutputDir $images
    } finally {
        foreach($image in Get-ChildItem -LiteralPath $images -File -Filter '*.png'){
            $created+=$image.FullName
            $files+="scripts\lib\lw_keys\$($image.Name)"
        }
    }
    & "$Sdk\bin\vise-mod-test.exe" "$stage\scripts" --tests "$PSScriptRoot\tests" --lib $kit --plugin "$Sdk\bin\vise-luau.asi" --natives $map
    if($LASTEXITCODE -ne 0){throw 'VISE tests failed'}
    if(!$TestOnly){
        $dest=Join-Path $PSScriptRoot 'LivingWorld-1.0.0.zip'
        $zip=[IO.Compression.ZipFile]::Open("$stage\release.zip",'Create')
        $created+="$stage\release.zip"
        try {
            foreach($path in ($files+@('README.md'))){
                $source=if($path -eq 'README.md'){"$PSScriptRoot\$path"}else{"$stage\$path"}
                $null=[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$source,$path.Replace('\','/'))
            }
        } finally {$zip.Dispose()}
        $zip=[IO.Compression.ZipFile]::OpenRead("$stage\release.zip")
        try {
            foreach($path in ($files+@('README.md'))){
                $reader=$zip.GetEntry($path.Replace('\','/')).Open()
                try {$hash=(Get-FileHash -InputStream $reader).Hash} finally {$reader.Dispose()}
                $original=if($path.EndsWith('.png')){"$stage\$path"}else{"$PSScriptRoot\$path"}
                if($hash -ne (Get-FileHash -LiteralPath $original).Hash){throw "Mismatch $path"}
            }
        } finally {$zip.Dispose()}
        Copy-Item -LiteralPath "$stage\release.zip" -Destination $dest -Force
        Get-FileHash -LiteralPath $dest | Format-List
    }
} finally {
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
    foreach($f in $created){if(Test-Path -LiteralPath $f){Remove-Item -LiteralPath $f}}
    foreach($dir in @("$stage\scripts\lib\lw_keys","$stage\scripts\lib","$stage\scripts",$stage)){
        if([IO.Directory]::Exists($dir) -and ![IO.Directory]::GetFileSystemEntries($dir).Length){[IO.Directory]::Delete($dir,$false)}
    }
}
