# Recheck each project sharing these game references after a successful refresh.
param([Parameter(Mandatory)] [string] $GameDir)
$ErrorActionPreference = 'Stop'
foreach ($directory in Get-ChildItem -LiteralPath $GameDir -Directory) {
    if ($directory.Name -in 'libs','obj','bin','game_code') { continue }
    foreach ($project in Get-ChildItem -LiteralPath $directory.FullName -Filter '*.csproj' -File) {
        & "$PSScriptRoot/Test-SavedResolution.ps1" -ProjectDir $directory.FullName -ProjectFile $project.FullName -Libs "$GameDir/libs" -Prepare
    }
}
