$ErrorActionPreference='Stop'
. "$PSScriptRoot\TrialStartup.ps1"
$fixture=Join-Path $env:TEMP ("Meditation-startup-"+[guid]::NewGuid().ToString('N')+'.log')
$dll='E:\GTA\ModsDev\Meditation\runs\sleep-0.10.11\mods\Meditation.dll'
$formal='E:\GTA\VODKA\mods\Meditation.dll'
$header='[2056703] Meditation 0.10.11 alpha. VODKA.'
$good=$header+[Environment]::NewLine+'[2056921] Callbacks installed. Waiting for script timer.'
$old=$good.Replace('0.10.11','0.10.0')
function Assert-TrialState([string]$Text,[string]$Module,[string]$Expected) {
    $actual=Get-MeditationStartupState $Text $Module $dll '0.10.11'
    if($actual -ne $Expected){throw "Expected $Expected, got $actual"}
}
try {
    [IO.File]::WriteAllText($fixture,$good+[Environment]::NewLine)
    $offset=(Get-Item $fixture).Length
    Assert-TrialState (Read-MeditationLaunchLog $fixture $offset) $dll 'Starting'
    [IO.File]::AppendAllText($fixture,$old+[Environment]::NewLine)
    Assert-TrialState (Read-MeditationLaunchLog $fixture $offset) $dll 'WrongVersion'
    Assert-TrialState $old $formal 'WrongDll'
    Assert-TrialState $good $formal 'WrongDll'
    Assert-TrialState $header $dll 'Starting'
    Assert-TrialState ($header+' Disabled.') $dll 'Disabled'
    Assert-TrialState $good '' 'Starting'
    [IO.File]::AppendAllText($fixture,$good)
    Assert-TrialState (Read-MeditationLaunchLog $fixture $offset) $dll 'Loaded'
    Write-Output 'PASS 8 offline startup checks (simulated modules and log events).'
} finally {if(Test-Path -LiteralPath $fixture){Remove-Item -LiteralPath $fixture}}
