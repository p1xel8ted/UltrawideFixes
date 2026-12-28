$ErrorActionPreference = 'Stop'
# A failed camera check must also invalidate the previous build.
$asi = "$PSScriptRoot\bin\MVCI.Ultrawide.asi"
foreach ($file in $asi,"$asi.build.json") {
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}
& "$PSScriptRoot\tests\Camera.ps1"
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Libraries advapi32.lib,version.lib
