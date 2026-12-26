param([ValidateSet('Solo','Host','Join','Editor')] [string]$Mode = 'Solo',
      [int]$Port = 7777, [ValidateRange(1,3)][int]$Guest = 1)
$Root = Split-Path -Parent $PSScriptRoot
$UE = Join-Path (Split-Path -Parent $Root) 'UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe'
$Options = @()
if ($Mode -eq 'Host') { $Options += '/Game/G1/Post06?listen' }
if ($Mode -eq 'Join') { $Options += "127.0.0.1:${Port}?Guest=$Guest" }
if ($Mode -ne 'Editor') { $Options += @('-game', '-AssetGatherAll=false', '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False', '-windowed', '-ResX=1280', '-ResY=720', "-port=$Port", '-NoSplash') }
& $UE "$Root\Dobroi.uproject" @Options
