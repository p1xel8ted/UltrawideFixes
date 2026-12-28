$ErrorActionPreference = 'Stop'
# Invalidate old output before running Kena's checks, just like Build-Native.
foreach ($suffix in '', '.build.json') {
    $file = "$PSScriptRoot\bin\Kena.Ultrawide.asi$suffix"
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio C++ x86/x64 build tools.' }
$work = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "Kena-$([guid]::NewGuid())")
$oldPath = $env:Path
Push-Location $work.FullName
try {
    Copy-Item -LiteralPath "$PSScriptRoot\Kena.Ultrawide.ini" -Destination .\presets.ini
    $env:Path = "$installer;$oldPath"
    $mh = "$PSScriptRoot\..\MVCI\minhook\src"
    $sources = '"{0}\buffer.c" "{0}\hook.c" "{0}\trampoline.c" "{0}\hde\hde64.c"' -f $mh
    $setup = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul' -f $vs
    cmd.exe /d /c "$setup && cl /nologo /O2 /EHsc `"$PSScriptRoot\PresetTests.cpp`" $sources /link user32.lib version.lib advapi32.lib && .\PresetTests.exe"
    if ($LASTEXITCODE) { throw 'Kena preset checks failed.' }
} finally {
    $env:Path = $oldPath
    Pop-Location
    try { Remove-Item -LiteralPath $work.FullName -Recurse -Force }
    catch {
        Start-Sleep -Milliseconds 500
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}

& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Libraries advapi32.lib,version.lib
Get-FileHash "$PSScriptRoot\bin\Kena.Ultrawide.asi"
