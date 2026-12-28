# From the repo root with PowerShell 7, MSVC and the Windows SDK:
# pwsh -File src/MVCI/tests/Training.ps1           # strict geometry comparison
# pwsh -File src/MVCI/tests/Training.ps1 -SelfTest # detector controls and owner checks
# Exit 1 for build or invariant failures. Strict mode also exits 2 for fallback differences.
param([switch]$SelfTest)
$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$temp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid()))
$savedPath = $env:Path
$savedDirectory = [Environment]::CurrentDirectory
Push-Location $temp.FullName
try {
    $env:Path = "$installer;$savedPath"
    $setup = "$vs\VC\Auxiliary\Build\vcvars64.bat"
    $mh = Resolve-Path "$PSScriptRoot\..\minhook\src"
    $assemble = 'ml64 /nologo /c "{0}\MockSetter.asm"' -f $PSScriptRoot
    $compile = 'cl /nologo /EHsc /W3 "{0}\Training.cpp" MockSetter.obj "{1}\buffer.c" "{1}\hook.c" "{1}\trampoline.c" "{1}\hde\hde64.c" /link /incremental:no user32.lib advapi32.lib version.lib' -f $PSScriptRoot,$mh
    cmd /d /c "`"$setup`" >nul && $assemble && $compile"
    if ($LASTEXITCODE) { throw 'Training fixture build failed.' }
    if ($SelfTest) { & .\Training.exe --self-test } else { & .\Training.exe }
    $result = $LASTEXITCODE
}
finally {
    $env:Path = $savedPath
    Pop-Location
    [Environment]::CurrentDirectory = $savedDirectory
    Remove-Item -LiteralPath $temp.FullName -Recurse -Force
}
exit $result
