# Observe one approved setup run. The caller owns the launcher, wait and shutdown.
# The ordinary build only checks previous evidence and never launches anything.
#requires -Version 7
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $Project,
    [Parameter(Mandatory)][scriptblock] $RunSetup,
    [string] $Configuration = 'Debug',
    [string] $LogPath
)
$ErrorActionPreference = 'Stop'
$observation = Join-Path ([IO.Path]::GetTempPath()) "interop-$([guid]::NewGuid()).json"
$options = @{
    Project = (Get-Item -LiteralPath $Project).FullName
    Configuration = $Configuration
    Observation = $observation
}
if ($LogPath) { $options.LogPath = [IO.Path]::GetFullPath($LogPath, $PWD.Path) }

function Invoke-Observation([string] $Phase, [string] $Expected) {
    $result = & pwsh -NoProfile -NonInteractive -File "$PSScriptRoot/Provenance.ps1" @options -Phase $Phase
    $result | ForEach-Object { Write-Host $_ }
    if ($LASTEXITCODE -ne 0 -or !($result -match "IL2CPP interop $Expected ")) {
        throw "Could not verify the $Phase step for $Project."
    }
}

try {
    Invoke-Observation Before captured
    & $RunSetup
    if ($LASTEXITCODE -ne 0) { throw "Setup failed (exit $LASTEXITCODE)." }
    Invoke-Observation After recorded
} finally {
    [IO.File]::Delete($observation)
}
