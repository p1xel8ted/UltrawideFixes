& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Libraries advapi32.lib,version.lib
Get-FileHash "$PSScriptRoot\bin\Kena.Ultrawide.asi"
