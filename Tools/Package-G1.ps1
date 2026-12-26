param([switch]$SkipBuild,[switch]$ReuseCook)
$ErrorActionPreference='Stop'
$Project=Split-Path -Parent $PSScriptRoot
$Engine=Join-Path (Split-Path -Parent $Project) 'UE_5.9\Engine'
$Uat=Join-Path $Engine 'Build\BatchFiles\RunUAT.bat'
$Archive=Join-Path $Project 'Builds\G2-0.3.0'
$Log=Join-Path $Project 'Saved\Logs\Package-G1.log'
if (!$SkipBuild) {
    foreach ($Target in 'DobroiEditor','Dobroi') {
        & "$PSScriptRoot\Build.ps1" $Target
        if ($LASTEXITCODE) { throw "Build failed for $Target" }
    }
}
$Cook=if ($ReuseCook) {'-skipcook'} else {'-cook'}
$Options=@('BuildCookRun',"-project=$Project\Dobroi.uproject",'-noP4','-nocompileuat','-nocompileeditor',
    '-platform=Win64','-clientconfig=Development','-target=Dobroi','-skipbuild',$Cook,'-map=/Game/G1/Post06',
    '-nozenstore','-stage','-pak','-iostore','-package','-prereqs','-nodebuginfo','-archive',
    "-archivedirectory=$Archive",'-utf8output','-unattended')
& $Uat @Options 2>&1 | Tee-Object -FilePath $Log
if ($LASTEXITCODE -or !(Test-Path -LiteralPath "$Archive\Windows\Dobroi.exe")) {
    throw "Packaging failed. See $Log"
}

foreach ($File in 'START-RU.txt','Host-Local.cmd','Join-Local.cmd','Play-Range.cmd','Host-Range.cmd','Post-Only.cmd','Join-1.cmd','Join-2.cmd','Join-3.cmd') {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "Windows\$File") -Destination "$Archive\Windows\$File" -Force
}
