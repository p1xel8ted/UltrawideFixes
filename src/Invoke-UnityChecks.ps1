# New fixes can select an executable. A Mono refresh already has the exact Managed folder.
# The local git setting is shared by all worktrees and keeps private tool paths out of projects.
[CmdletBinding()]
param(
    [Parameter(Mandatory, ParameterSetName='New')][string]$GamePath,
    [Parameter(Mandatory, ParameterSetName='Refresh')][string]$ManagedPath,
    [Parameter(Mandatory, ParameterSetName='Build')][switch]$Build
)
$ErrorActionPreference = 'Stop'
$tools = if (Get-Command git -ErrorAction SilentlyContinue) {
    git -C $PSScriptRoot config --local --get ultrawide.ghidraTools 2>$null
}
if (!$tools -and $Build) { return }
if ($tools -and !(Test-Path -LiteralPath "$tools\tools\Test-UnityFix.ps1" -PathType Leaf)) {
    throw "Check ultrawide.ghidraTools. Missing Unity checks under $tools."
}
if ($Build) {
    $ManagedPath = $env:FixManaged
    $GamePath = $env:FixGame
    if ($env:FixPlayer) { $GamePath = Join-Path $GamePath $env:FixPlayer }
}
if ($ManagedPath) {
    $managed = Get-Item -LiteralPath $ManagedPath
    if ($managed.Name -ne 'Managed' -or $managed.Parent.Name -notlike '*_Data') { return }
    $data = $managed.Parent
    $il2cpp = $false
} else {
    $inputItem = Get-Item -LiteralPath $GamePath
    if (!$inputItem.PSIsContainer -and $inputItem.Extension -ne '.exe') { throw "Select a game folder or executable." }
    $folder = if ($inputItem.PSIsContainer) { $inputItem.FullName } else { $inputItem.DirectoryName }
    $dirs = @(Get-ChildItem -LiteralPath $folder -Directory -Filter '*_Data')
    $data = if (!$inputItem.PSIsContainer) { $dirs | Where-Object Name -eq "$($inputItem.BaseName)_Data" }
    if (!$data -and $dirs.Count -eq 1) { $data = $dirs[0] }
    $metadata = 'il2cpp_data\Metadata\global-metadata.dat'
    $il2cpp = $Build -or (Test-Path -LiteralPath "$folder\GameAssembly.dll" -PathType Leaf) -or
        ($data -and (Test-Path -LiteralPath "$($data.FullName)\$metadata" -PathType Leaf))
    if ($tools -and $il2cpp) {
        $choice = & "$tools\scripts\Resolve-Il2CppGame.ps1" -GamePath $inputItem.FullName
        $data = Get-Item -LiteralPath $choice.DataDir
    }
    if (!$data) { throw "Select the matching game executable in $folder. Data folders found: $($dirs.Name -join ', ')" }
}
if ($tools) {
    & "$tools\tools\Test-UnityFix.ps1" -DataDir $data.FullName -Il2Cpp:$il2cpp -FromBuild:$Build
} else {
    Write-Warning 'Unity scene tools unavailable in this checkout. Set git config --local ultrawide.ghidraTools to the ghidra-tools folder to enable them.'
}
if ($PSCmdlet.ParameterSetName -eq 'New') {
    [pscustomobject]@{
        DataDir = $data
        Il2Cpp = $il2cpp
        Player = if (!$inputItem.PSIsContainer) { $inputItem.Name }
    }
}
