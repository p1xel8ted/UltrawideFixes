# Evaluate the same paths and conditional references as the build, without building or launching.
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Project,
    [ValidateSet('Check','Before','After')] [string] $Phase = 'Check',
    [string] $Observation,
    [string] $Configuration = 'Debug',
    [string] $LogPath
)
$ErrorActionPreference = 'Stop'
if ($Phase -ne 'Check' -and !$Observation) { throw 'Supply a unique temporary -Observation path for each launch.' }
$env:UW_Observation = if ($Observation) { [IO.Path]::GetFullPath($Observation, $PWD.Path) }
$env:UW_Log = if ($LogPath) { [IO.Path]::GetFullPath($LogPath, $PWD.Path) }
dotnet msbuild $Project -nologo -t:CheckInteropProvenance "-p:Configuration=$Configuration" "-p:_InteropPhase=$Phase"
exit $LASTEXITCODE
