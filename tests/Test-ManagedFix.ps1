# Run from Directory.Build.targets in a fresh PowerShell process.
param(
    [Parameter(Mandatory)] [string] $PluginPath,
    [Parameter(Mandatory)] [string] $ProjectFile,
    [string] $ProjectVersion,
    [string] $Sources,
    [string] $Fixture,
    [string] $Libs
)
$ErrorActionPreference = 'Stop'
# Some older projects only set FileVersion. Ignore the SDK's default Version in those.
if ($ProjectVersion -and (Select-String -LiteralPath $ProjectFile -Pattern '<Version[ >]' -Quiet)) {
    & "$PSScriptRoot/Test-PluginVersion.ps1" -PluginPath $PluginPath -Version $ProjectVersion
} else {
    & "$PSScriptRoot/Test-PluginVersion.ps1" -PluginPath $PluginPath
}
& "$PSScriptRoot/SavedResolution/Test-SavedResolution.ps1" -ProjectDir (Split-Path $ProjectFile) -ProjectFile $ProjectFile -Fixture $Fixture -Libs $Libs -Sources $Sources
& "$PSScriptRoot/DisplayChecks/Test-DisplayCallbacks.ps1" -ProjectFile $ProjectFile -Sources $Sources
