$ErrorActionPreference = 'Stop'
# A failed installation test must leave no stale build for packaging.
$asi = "$PSScriptRoot\bin\WarriorsAbyss.Ultrawide.asi"
foreach ($file in $asi,"$asi.build.json") {
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}
& "$PSScriptRoot\tests\Install.ps1"
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Assembly SlotSize.asm -Libraries advapi32.lib,version.lib
