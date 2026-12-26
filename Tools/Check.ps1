param([ValidateSet(1,2,3,4)] [int]$Players = 1, [switch]$Render,[switch]$Handoff,[switch]$Packaged,[switch]$Range,[switch]$Chapter,[ValidateRange(0,3)][int]$Hero=0,[switch]$Rejoin,[ValidateRange(0,15)][int]$LobbyMask=0)
$ErrorActionPreference = 'Stop'
if ($LobbyMask) {
    $Chapter=$true
    $Players=([Convert]::ToString($LobbyMask,2).Replace('0','')).Length
}
$Root = Split-Path -Parent $PSScriptRoot
$UE = Join-Path (Split-Path -Parent $Root) 'UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if ($Handoff -and $Players -lt 2) { throw 'Use two or four players for handoff' }
if ($Packaged) {
    $UE=Join-Path $Root 'Builds\G2-0.3.0\Windows\Dobroi\Binaries\Win64\Dobroi.exe'
}
$Port = 18670 + $Players + $(if ($Handoff) { 10 } else { 0 })
$TestOption=if ($Range) { "-Range -RangeTest=$Players" } elseif ($Handoff) { "-G1Handoff=$Players" } else { "-G1Test=$Players" }
$Run = "G1-$Players" + $(if ($Render) { '-render' } elseif ($Handoff) { '-handoff' })
if ($Chapter) { $Run="G2-$Players-H$Hero" + $(if ($Render) { '-render' }); $Port+=80+10*$Hero; $TestOption="-G2Test=$Players -Hero=$Hero" }
if ($LobbyMask) {
    $TestOption+=" -G2Mask=$LobbyMask"
    $Run="Lobby-$LobbyMask"
    $Port=19100+$LobbyMask
}
if ($Rejoin) {
    if (!$Chapter -or $Players -ne 2) {throw 'Rejoin requires -Chapter -Players 2'}
    $TestOption+=' -G2Return'
    $Run+='-rejoin'
    $Port+=200
}
if ($Range) { $Run="Range-$Run"; $Port+=50 }
if ($Packaged) { $Run="Standalone-$Run" }
$Logs = Join-Path $Root 'Saved\Logs'
New-Item -Path $Logs -ItemType Directory -Force | Out-Null
$Processes = @()
$Paths = @()
function Start-DobroiCheck([int]$Index, [switch]$Again) {
    $Log = Join-Path $Logs "$Run-$Index.log"
    if ($Again) { $Log = Join-Path $Logs "$Run-$Index-return.log" }
    if (Test-Path -LiteralPath $Log) {
        Copy-Item -LiteralPath $Log -Destination "$Log.$((Get-Date).Ticks).previous"
        Clear-Content -LiteralPath $Log
    }
    $Map = '/Game/G1/Post06'
    if ($Index -gt 0) { $Map = "127.0.0.1:$Port" }
    elseif ($Players -gt 1) { $Map += '?listen' }
    if ($Chapter -and $Index -gt 0) { $Map+="?Guest=$Index" }
    $Params = @("`"$Root\Dobroi.uproject`"", $Map, '-game', '-unattended', '-nosound', '-nop4', '-nosplash',
        '-NoCrashDialog', '-AssetGatherAll=false', '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False', '-NoLiveCoding', '-multihome=127.0.0.1',
        "-port=$Port", $TestOption, "-QAIndex=$Index", "-abslog=`"$Log`"", '-NoSteam', '-NoScreenMessages', '-ExecCmds="t.MaxFPS 60"')
    if ($Packaged) {
        $UserDir=Join-Path $Root "Saved\NetworkQA\$Run-$Index"
        New-Item -Path $UserDir -ItemType Directory -Force | Out-Null
        $Params = @($Map,"-userdir=$UserDir") + $Params[3..($Params.Length-1)]
    }
    if ($Again) { $Params += "-QAAgain" }
    if ($Render) { $Params += @('-RenderOffscreen','-d3d11','-windowed','-ResX=1280','-ResY=720') }
    else { $Params += @('-nullrhi','-NoShaderCompile') }
    Start-Process -FilePath $UE -ArgumentList $Params -WindowStyle Hidden -PassThru
}
$Good = $true
try {
    for ($I=0; $I -lt $Players; ++$I) {
        $Processes += Start-DobroiCheck $I
        $Paths += Join-Path $Logs "$Run-$I.log"
        if ($I -eq 0 -and $Players -gt 1) {
            $Limit = (Get-Date).AddMinutes(3)
            Start-Sleep -Seconds 2
            while (!(Test-Path -LiteralPath $Paths[0]) -or !(Select-String -LiteralPath $Paths[0] -Pattern 'G1 POST06 ready|BDR90 ready' -Quiet)) {
                if ($Processes[0].HasExited -or (Get-Date) -gt $Limit) { throw 'Server failed to start' }
                Start-Sleep -Seconds 1
            }
        }
    }
    if ($Rejoin) {
        if (!$Processes[1].WaitForExit(65000) -or !(Select-String -LiteralPath $Paths[1] -Pattern 'G2 QA returning guest leaves' -Quiet)) {
            throw 'Expected initial guest exit'
        }
        Start-Sleep -Seconds 2
        $Processes += Start-DobroiCheck 1 -Again
        $Paths += Join-Path $Logs "$Run-1-return.log"
    }
    $Limit = (Get-Date).AddMinutes($(if ($Render) { 15 } else { 6 }))
    foreach ($Process in $Processes) {
        while (!$Process.HasExited) {
            if ((Get-Date) -gt $Limit) { throw 'Timed out' }
            Start-Sleep -Seconds 1
        }
        $Process.WaitForExit()
        Write-Output "Process $($Process.Id) exited $($Process.ExitCode)"
        if ($Process.ExitCode -ne 0) { $Good = $false }
    }
    foreach ($Path in $Paths) {
        $Lines = Select-String -LiteralPath $Path -Pattern 'G1CHECK|G1 POST06|Error:|Fatal error'
        $Lines | ForEach-Object { $_.Line }
        if (!($Lines.Line -match 'G1CHECK FINISH.*result=OK') -or ($Lines.Line -match 'G1CHECK FAIL|Error:')) { $Good = $false }
    }
} finally {
    foreach ($Process in $Processes) {
        if (!$Process.HasExited) { $Process.Kill() }
    }
}
if (!$Good) { exit 1 }
exit 0
