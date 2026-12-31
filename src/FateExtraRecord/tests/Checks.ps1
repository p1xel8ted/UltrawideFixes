$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$setup = "$vs\VC\Auxiliary\Build\vcvars64.bat"
$native = Resolve-Path "$PSScriptRoot\..\..\Native"
$mh = Resolve-Path "$PSScriptRoot\..\..\MVCI\minhook"
$compile = 'cl /nologo /std:c++17 /utf-8 /Od /MT /EHsc /UNDEBUG /I"{0}" /I"{1}\include" "{2}\Checks.cpp" "{1}\src\buffer.c" "{1}\src\hook.c" "{1}\src\trampoline.c" "{1}\src\hde\hde64.c" /link user32.lib version.lib' -f $native,$mh,$PSScriptRoot
$root = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName
$name = "FateExtraRecord-Checks-$([guid]::NewGuid())"
$temp = New-Item -ItemType Directory -Path (Join-Path $root $name)
$savedPath = $env:Path
Push-Location -LiteralPath $temp.FullName
try {
    $env:Path = "$installer;$savedPath"
    cmd.exe /d /c "`"$setup`" >nul && $compile && .\Checks.exe"
    if ($LASTEXITCODE) { throw 'Fate/EXTRA Record checks or compilation failed.' }
} finally {
    $env:Path = $savedPath
    Pop-Location
    if ($temp.FullName -eq (Join-Path $root $name)) {
        Remove-Item -LiteralPath $temp.FullName -Recurse -Force
    }
}
