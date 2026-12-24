#requires -Version 7.3
param([switch]$CheckOnly)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
$oldTemp=$env:TEMP
$oldTmp=$env:TMP
Push-Location $PSScriptRoot
try{
    $env:TEMP=$env:TMP=(New-Item -ItemType Directory -Force -Path "$PSScriptRoot\build\tmp").FullName
    . "$PSScriptRoot\tools\AppTrial.ps1"
    $root="$PSScriptRoot\contract"
    Test-WumingConfig $root
    Test-PhoneHelper $phoneHelper
    $sdkDir='E:\GTA\ModsDev\_tools\VISE-offline-0.9.1'
    $cfg=Get-Content -LiteralPath "$env:APPDATA\app.skuza.vodka\launcher-config.json" -Raw |ConvertFrom-Json
    Test-ViseFiles $viseBase (Join-Path $cfg.paths.gameDir 'game_scarlett_master.exe')
    $catalog="$viseBase\profiles\natives.1.0.2.1.json"
    $bindings=(Get-Content -LiteralPath $catalog -Raw |ConvertFrom-Json).natives
    $combat=@{
        'PED::IS_PED_IN_ANY_VEHICLE'='0xE2DA35F466854298'
        'PED::IS_PED_ON_FOOT'='0x4C80A64DFE011982'
        'ENTITY::GET_ENTITY_SPEED'='0x5ACC207E04945AEF'
        'WATER::GET_WATER_HEIGHT_NO_WAVES'='0x5D9D3FC0230C96F5'
        'PED::GET_VEHICLE_PED_IS_USING'='0xE5D157829F6B52FE'
        'WATER::GET_WATER_HEIGHT'='0xD77EC09603574DC0'
        'PATH::GET_SAFE_COORD_FOR_PED'='0x75BE663549E37178'
        'PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING'='0x34DBCCABDC3002B3'
        'PATH::_FIND_CLOSEST_NAVMESH_POINT'='0x46B2A15AF2D22DCF'
        'MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD'='0x9CE61954D5D63565'
        'ENTITY::IS_ENTITY_IN_WATER'='0x53BB98DC221A3EDA'
        'ENTITY::SET_ENTITY_COORDS_NO_OFFSET'='0x53E25C7ADC65CCAE'
        'STREAMING::REQUEST_COLLISION_AT_COORD'='0x9D5FCC36F5C8DF0E'
        'PLAYER::_GET_CURRENT_PLAYER_ID'='0x726FFB7950D1EB82'
        'PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_VALUE'='0xDBC5FD94E329B1B7'
        'PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_VALUE'='0x4FA3A918D3A62600'
        'PLAYER::_GET_STORY_CHARACTER_TEMPERAMENT_CONDITION'='0x8E7E5529D775CC9F'
        'PLAYER::_SET_STORY_CHARACTER_TEMPERAMENT_CONDITION'='0xB99BA0E3611EFFBB'
        'PED::GET_PED_SOURCE_OF_DEATH'='0x147B8D736C3749B2'
        'PED::_SET_PRESET_OUTFIT_FOR_PED'='0x047A20AA90AD25A6'
        'PED::SET_PED_SHOULD_PLAY_FLEE_SCENARIO_EXIT'='0x13CCE58F11127050'
        'PED::_UNBLOCK_PED_FLEE_TASK'='0xEDF5173E2EC6C616'
        'TASK::_TASK_FLEE_COORD_ADVANCED'='0xE66892DEEDA3D25F'
        'TASK::TASK_FLEE_COORD'='0x40B49B1BA7BD7DB7'
        'TASK::TASK_FLEE_PED'='0x9202831602BAE8A5'
        'ENTITY::_GET_ENTITIES_NEAR_POINT'='0xF9ACE1E1A64A83B4'
        'ENTITY::SET_ENTITY_ONLY_DAMAGED_BY_PLAYER'='0xCF6A2BCFB8CA6797'
        'PED::IS_PED_A_PLAYER'='0x73934974EDACB3CB'
        'PED::IS_PED_HUMAN'='0x566D8862467FF9E2'
        'PED::_IS_PED_A_COP'='0xCC532654BF7AE433'
        'PED::IS_PED_FLEEING'='0xC7E07B7D44331FF4'
        'ENTITY::IS_ENTITY_ON_SCREEN'='0x272487E09EC3EA2A'
        'PED::SET_PED_COMBAT_ATTRIBUTES'='0xF86A1FE660886B8C'
        'PED::SET_PED_FLEE_ATTRIBUTES'='0x837128368F5D2EEC'
        'TASK::TASK_COMBAT_PED'='0xF8453B7B0E991B7B'
        'PED::IS_PED_IN_COMBAT'='0x9959D871B7A60E03'
        'MAP::DOES_BLIP_EXIST'='0xBF7F4C4E327D05E8'
        'MAP::GET_BLIP_COORDS'='0x684259FCDFE3CE68'
        'MAP::SET_BLIP_COORDS'='0x1DC2B631B0098B0A'
        'MAP::_BLIP_SET_ATTACHED_ENTITY'='0x62918CED7CBC0752'
    }
    foreach($binding in $bindings){
        if($combat.ContainsKey($binding.name) -and $combat[$binding.name] -eq $binding.hash){
            $combat.Remove($binding.name)
        }
    }
    if($combat.Count){throw "Missing outbreak natives $($combat.Keys)"}
    'PASS outbreak AI and map native bindings for 1.0.2.1'
    'PASS VISE 0.9.1, helper, game, entry and contract modules'
    & "$sdkDir\bin\vise-mod-test.exe" "$root\scripts" --tests "$PSScriptRoot\tests\contract" --lib "$sdkDir\lib" --plugin "$sdkDir\bin\vise-luau.asi" --natives $catalog
    if($LASTEXITCODE){throw 'Contract tests failed'}
    if(!$CheckOnly){
        foreach($file in @(Get-AppNames)+@('licenses\VISE.txt')){
            $null=New-Item -ItemType Directory -Path (Split-Path "$PSScriptRoot\dist\$file") -Force
            Copy-Item -LiteralPath "$root\$file" -Destination "$PSScriptRoot\dist\$file"
            if((Get-FileHash "dist\$file").Hash -ne (Get-FileHash "$root\$file").Hash){throw "Build mismatch $file"}
        }
        Test-WumingConfig "$PSScriptRoot\dist"
        'PASS Wuming 0.6.11 contract fork built'
    }
}finally{
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
    Pop-Location
}
