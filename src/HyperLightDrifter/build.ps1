param([switch]$Probe)
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Probe:$Probe -Libraries @()
