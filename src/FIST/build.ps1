param([switch]$Probe)
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\tests\Check.ps1"
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Arch x64 -Probe:$Probe
