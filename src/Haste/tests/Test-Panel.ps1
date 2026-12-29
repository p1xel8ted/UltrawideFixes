$ErrorActionPreference = 'Stop'
Add-Type -Path "$PSScriptRoot/PanelTests.cs", "$PSScriptRoot/../Haste/ScaleForcer.cs"
[Haste.PanelTests]::Run()
