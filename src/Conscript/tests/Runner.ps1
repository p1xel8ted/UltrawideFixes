# pwsh -NoProfile -File src/Conscript/tests/Runner.ps1
$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$stem = "Conscript-$([guid]::NewGuid())"
$savedPath = $env:Path
Push-Location ([IO.Path]::GetTempPath())
try {
    $env:Path = "$installer;$savedPath"
    cmd.exe /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cl /nologo /EHsc /O2 /W3 /UNDEBUG `"$PSScriptRoot\Runner.cpp`" /Fo:$stem.obj /Fe:$stem.exe /link user32.lib version.lib"
    if ($LASTEXITCODE) { throw 'Compilation failed.' }
    & ".\$stem.exe"
    if ($LASTEXITCODE) { throw 'Conscript tests failed.' }
}
finally {
    $env:Path = $savedPath
    foreach ($path in "$stem.obj","$stem.exe") {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    Pop-Location
}
