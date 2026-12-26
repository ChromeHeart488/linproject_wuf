param([ValidateSet('DobroiEditor','Dobroi')] [string]$Target = 'DobroiEditor')
$ErrorActionPreference = 'Stop'
$Project = Split-Path -Parent $PSScriptRoot
$Engine = Join-Path (Split-Path -Parent $Project) 'UE_5.9\Engine'
$Dotnet = Join-Path $Engine 'Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe'
$UBT = Join-Path $Engine 'Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll'
$Logs = Join-Path $Project 'Saved\Logs'
New-Item -Path $Logs -ItemType Directory -Force | Out-Null
Push-Location (Join-Path $Engine 'Source')
try {
    & $Dotnet $UBT $Target Win64 Development "-Project=$Project\Dobroi.uproject" -WaitMutex -NoUBA -MaxParallelActions=5 "-Log=$Logs\Build-$Target.log"
    exit $LASTEXITCODE
} finally { Pop-Location }
