# Loaded only by the isolated phone test. Do not use the VISE installer or load old ASIs.
$viseBase='E:\GTA\ModsDev\_tools\VISE-runtime-0.9.1'
$viseExpected=@{
    'xinput1_4.dll'='D7C99836D98DDC784B886C10105C8AB752DEC76D12A0F8D34F92EE90670CAC50'
    'vise_core.dll'='B461C2D9BAC32926D1C7D84F6119F20C34B70F283B6FB844102EA81044ECE710'
    'plugins\vise-luau.asi'='BCB3DCB57A54F5482BCC460EF8C9FDDE5D35CFD7D7B3FF72F8E04E97E4B5805D'
    'profiles\1.0.2.1.json'='4716AFF968E8541F5920D983673C901961A6A1DB96353110E928FF70D6BDFA22'
    'profiles\natives.1.0.2.1.json'='2AE5631F14F1C71BA3309EC6371226841128AF288C10C6068C3819B2E24E15FD'
    'licenses\VISE.txt'='F2ABFC0F7F7168FFC35149304D20099C85CBE78C48BD64DD51B91775611E0C15'
    'licenses\Luau.txt'='C7C6F287CC2594EEC205AAC1A5561D2A9D12C375483AFF6B32F379DA99544F84'
}
function Test-ViseFiles([string]$Folder,[string]$GameFile){
    foreach($key in $viseExpected.Keys){
        if((Get-FileHash -LiteralPath "$Folder\$key").Hash -ne $viseExpected[$key]){throw "VISE file mismatch $key"}
    }
    $profile=Get-Content -LiteralPath "$Folder\profiles\1.0.2.1.json" -Raw|ConvertFrom-Json
    if($profile.build -ne '1.0.2.1' -or $profile.sha256 -ne (Get-FileHash -LiteralPath $GameFile).Hash){throw 'Unsupported game build'}
}
$phoneHelper='E:\GTA\ModsDev\_tools\PhoneHelper-0.17.3\drug-inv.asi'
function Test-PhoneHelper([string]$File){
    if((Get-Item -LiteralPath $File).LinkType -or (Get-FileHash -LiteralPath $File).Hash -ne '67D52EEBA650BADADA12AA0D2D7E91537A106F0B4238EB7CF801172A03BBD19A'){throw 'Unexpected phone helper'}
    $bytes=[IO.File]::ReadAllBytes($File)
    if([BitConverter]::ToUInt16($bytes,([BitConverter]::ToInt32($bytes,60)+4)) -ne 0x8664 -or
        ![Text.Encoding]::ASCII.GetString($bytes).Contains('vise_plugin_init')){throw 'Not a VISE x64 plugin'}
}
function Test-WumingConfig([string]$Folder){
    # VISE 0.9.1 also gates the initial directory scan on enable_luau_watch.
    $lines=Get-Content -LiteralPath "$Folder\vise.ini"
    foreach($key in 'enable_luau_watch','enable_overlay'){
        $values=@($lines | Where-Object {$_ -match "^\s*$key\s*="})
        $expected=if($key -eq 'enable_overlay'){'false'}else{'true'}
        if($values.Count -ne 1 -or $values[0] -notmatch "^\s*$key\s*=\s*$expected\s*$"){
            throw "Wuming requires $key = $expected in $Folder\vise.ini"
        }
    }
    foreach($file in Get-AppNames){if(!(Test-Path -LiteralPath "$Folder\$file" -PathType Leaf)){throw "Missing $file"}}
    $main=Get-Content -LiteralPath "$Folder\scripts\wuming.luau" -Raw
    if(!$main.Contains('require("contractor_files")') -or !$main.Contains('require("contractor_tile")') -or
        !$main.Contains('pay_to_buckme = false') -or $main -match '\.page\(|SET_NEW_WAYPOINT|vise\.memory' -or
        !(Select-String -LiteralPath "$Folder\scripts\lib\contractor_yacht.luau" -SimpleMatch 'gold_route = false')){
        throw 'Unexpected phone or route configuration'
    }
    if(@(Get-ChildItem -LiteralPath "$Folder\scripts" -File -Filter '*.luau').Count -ne 1){throw 'Unexpected root script'}
}
function Get-AppNames {
    'scripts\lib\wuming_picture.luau','scripts\lib\wuming_profile.luau','scripts\lib\wuming_font_zh.luau'
    'licenses\Leonida-Undead.txt'
    'vise.ini','scripts\wuming.luau','scripts\lib\wuming_rules.luau','scripts\lib\wuming_zombies.luau','scripts\lib\wuming.png','scripts\lib\wuming_sites.luau'
    'licenses\LICENSE.txt','licenses\ADDITIONAL-TERMS.txt','scripts\lib\list_menu_helpers.luau','scripts\lib\prompt_helpers.luau'
    foreach($part in 'barge','carlist','crew','files','font','keys','kit','mansion','more','rank','routine','screen','snipe','stage','stealth','story','tile','yacht'){
        "scripts\lib\contractor_$part.luau"
    }
}
function Copy-WumingTrial([string]$Folder,[string]$Dist){
    Test-PhoneHelper $phoneHelper
    $null=New-Item -ItemType Directory -Path "$Folder\plugins" -Force
    Copy-Item -LiteralPath $phoneHelper -Destination "$Folder\plugins\drug-inv.asi"
    $manifest=@()
    foreach($name in @($viseExpected.Keys)+@(Get-AppNames)){
        $from=if($viseExpected.ContainsKey($name)){$viseBase}else{$Dist}
        $null=New-Item -ItemType Directory -Path (Split-Path -Parent "$Folder\$name") -Force
        Copy-Item -LiteralPath "$from\$name" -Destination "$Folder\$name"
        if($from -eq $Dist){$manifest+=[pscustomobject]@{File=$name;SHA256=(Get-FileHash -LiteralPath "$from\$name").Hash}}
    }
    $manifest|Export-Csv -LiteralPath "$Folder\app-files.csv"
}
function Test-WumingTrial([string]$Folder,[string]$GameFile){
    if((Get-Item -LiteralPath $Folder).Attributes -band [IO.FileAttributes]::ReparsePoint -or
        (Get-ChildItem -LiteralPath $Folder -Attributes ReparsePoint -Force -Recurse)){throw 'Unexpected link in app trial'}
    Test-ViseFiles $Folder $GameFile
    Test-WumingConfig $Folder
    Test-PhoneHelper "$Folder\plugins\drug-inv.asi"
    $appNames=@(Get-AppNames)
    $rows=@(Import-Csv -LiteralPath "$Folder\app-files.csv")
    if(($rows.File -join '|') -cne ($appNames -join '|')){throw 'Unexpected app manifest'}
    foreach($row in $rows){
        if((Get-FileHash -LiteralPath "$Folder\$($row.File)").Hash -ne $row.SHA256){throw "Changed app file $($row.File)"}
    }
    foreach($sub in 'plugins','mods','scripts','profiles'){
        foreach($item in Get-ChildItem -LiteralPath "$Folder\$sub" -Force -Recurse -File){
            $name=[IO.Path]::GetRelativePath($Folder,$item.FullName)
            # VISE writes this per-script career record on first settlement.
            if($name -eq 'scripts\.data\wuming.json'){continue}
            if($name -eq 'plugins\drug-inv.asi'){continue}
            if($name -notin $appNames -and !$viseExpected.ContainsKey($name) -and $item.Extension -notin '.log','.txt'){
                throw "Unexpected app dependency $name"
            }
        }
    }
    if(Test-Path -LiteralPath "$Folder\ViceHook.dll"){throw 'Unexpected second loader'}
}
