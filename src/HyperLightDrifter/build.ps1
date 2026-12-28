param([switch]$Probe, [string]$GameExe)
$ErrorActionPreference = 'Stop'

# Keep stale output out of packaging if the project tests fail before the shared build.
$asi = "$PSScriptRoot/bin/HyperLightDrifter.Ultrawide.asi"
foreach ($file in $asi, "$asi.build.json") {
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}

# Use the installed game when available. An explicit path must always pass.
if (!$GameExe) {
    $steam = (Get-ItemProperty HKCU:\Software\Valve\Steam -ErrorAction SilentlyContinue).SteamPath
    if ($steam -and (Test-Path "$steam/steamapps/libraryfolders.vdf")) {
        foreach ($line in Get-Content "$steam/steamapps/libraryfolders.vdf") {
            if ($line -match '^\s*"path"\s+"([^"]+)"') {
                $library = $Matches[1].Replace('\\','\')
                $exe = "$library\steamapps\common\HyperLightDrifter\HyperLightDrifter.exe"
                if (Test-Path -LiteralPath $exe) {
                    $GameExe = $exe
                    break
                }
            }
        }
    }
}
if ($GameExe) {
    $GameExe = (Resolve-Path -LiteralPath $GameExe).Path
    Write-Host "Checking game SHA-256 $((Get-FileHash -LiteralPath $GameExe).Hash)"
} else {
    Write-Warning 'Installed image check skipped. Supply -GameExe to test a local executable.'
}

$out = New-Item -Force -ItemType Directory "$PSScriptRoot/bin/tests"
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$setup = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul' -f $vs
$flags = if ($Probe) { '/DPROBE' } else { '' }
$mid = & "$PSScriptRoot\..\Native\Build-MidHook.ps1" -Arch x64
$oldPath = $env:Path
Push-Location $out.FullName
try {
    $env:Path = "$installer;$oldPath"
    cmd.exe /d /c "$setup && cl /nologo /EHsc /O2 /MT /UNDEBUG $flags $($mid.ClArgs) /I..\..\..\Native ..\..\tests.cpp ..\..\minhook\src\*.c ..\..\minhook\src\hde\hde64.c user32.lib version.lib /Fetests.exe"
    if ($LASTEXITCODE) { throw 'Could not compile Hyper Light Drifter tests' }
    & .\tests.exe $GameExe
    if ($LASTEXITCODE) { throw 'Hyper Light Drifter checks failed' }
} finally {
    $env:Path = $oldPath
    Pop-Location
}
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Probe:$Probe
