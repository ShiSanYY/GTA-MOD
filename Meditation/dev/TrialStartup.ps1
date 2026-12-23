# Only the new run's log suffix and its own module list count as launch evidence.
function Get-MeditationStartupState {
    param([string]$LogText,[string]$LoadedDll,[string]$ExpectedDll,[string]$Version)
    if($LoadedDll -and $LoadedDll -ine $ExpectedDll){return 'WrongDll'}
    $starts=[regex]::Matches($LogText,'(?m)^\[\d+\] Meditation ([\d.]+) alpha\.')
    if(!$starts.Count){return 'Starting'}
    $start=$starts[$starts.Count-1]
    if($start.Groups[1].Value -ne $Version){return 'WrongVersion'}
    $tail=$LogText.Substring($start.Index)
    if($tail.Contains('Disabled.')){return 'Disabled'}
    if(!$LoadedDll -or !$tail.Contains('Callbacks installed.')){return 'Starting'}
    return 'Loaded'
}
function Read-MeditationLaunchLog {
    param([string]$Path,[long]$Offset)
    if(!(Test-Path -LiteralPath $Path -PathType Leaf)){return ''}
    $file=[IO.File]::Open($Path,'Open','Read','ReadWrite')
    try {
        if($file.Length -le $Offset){return ''}
        $file.Position=$Offset
        $reader=[IO.StreamReader]::new($file)
        try {return $reader.ReadToEnd()} finally {$reader.Dispose()}
    } finally {$file.Dispose()}
}
