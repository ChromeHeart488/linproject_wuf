@echo off
setlocal
set "GAME=%~dp0Builds\G2-0.3.0\Windows\Dobroi.exe"
if exist "%GAME%" (
  "%GAME%" -PostOnly -windowed -ResX=1280 -ResY=720 -NoSplash
  exit /b
)
set "UE=%~dp0..\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%UE%" (
  echo UE 5.9 not found next to Dobroi.
  pause
  exit /b 1
)
"%UE%" "%~dp0Dobroi.uproject" /Game/G1/Post06 -game -PostOnly -windowed -ResX=1280 -ResY=720 -NoSplash -AssetGatherAll=false -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False
