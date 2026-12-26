param([switch]$NoReply, [switch]$Small)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Exe=Join-Path $Root 'Builds\G2-0.3.0\Windows\Dobroi.exe'
$Dir=Join-Path $Root ("Saved\Walk-" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path $Dir | Out-Null
$ArgsList=@('-G1Walk',"-userdir=$Dir","-abslog=$Dir\Run.log",'-RenderOffscreen','-d3d11','-windowed',
    '-NoScreenMessages','-nosplash','-unattended','-NoCrashDialog','-NoSteam','-NoVSync','-NonRealtimeAudio','-UseFixedTimeStep','-FPS=30')
if ($Small) { $ArgsList+=@('-ResX=960','-ResY=540') }
else { $ArgsList+=@('-ResX=1280','-ResY=720') }
if ($NoReply) { $ArgsList+='-G1SilentChoice' }
$Game=Start-Process -FilePath $Exe -WindowStyle Hidden -ArgumentList $ArgsList -PassThru -Wait
$Lines=Select-String -LiteralPath "$Dir\Run.log" -Pattern 'G1WALK|G1 KS-04|Error:|Fatal error'
$Lines.Line
if ($Game.ExitCode -or !($Lines.Line -match 'G1WALK FINISH frames=\d+ result=OK') -or ($Lines.Line -match 'G1WALK FAIL|Error:|Fatal error')) { exit 1 }
$Frames=(Get-ChildItem -LiteralPath "$Dir\Saved\G1Frames" -Filter *.jpg).Count
$Mix="$Dir\Saved\BouncedWavFiles\G1Mix.wav"
if (!$Frames -or !(Test-Path -LiteralPath $Mix)) { exit 1 }
$Encoder=Join-Path $Root 'Intermediate\EncodeWalk.exe'
if (Test-Path -LiteralPath $Encoder) {
    & $Encoder "$Dir\Saved\G1Frames" $Frames $Mix "$Dir\G1.mp4"
    if ($LASTEXITCODE) {exit 1}
}
Write-Output "Capture $Dir"
exit 0
