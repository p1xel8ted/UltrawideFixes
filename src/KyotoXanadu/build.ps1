$ErrorActionPreference = 'Stop'
foreach ($file in 'KyotoXanadu.Ultrawide.asi','KyotoXanadu.Ultrawide.asi.build.json') {
    if (Test-Path -LiteralPath "$PSScriptRoot\bin\$file") { Remove-Item -LiteralPath "$PSScriptRoot\bin\$file" }
}
& "$PSScriptRoot\tests\Check.ps1"
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Arch x64
