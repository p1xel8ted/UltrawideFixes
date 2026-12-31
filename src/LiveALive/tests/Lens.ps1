$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$setup = "$vs\VC\Auxiliary\Build\vcvars64.bat"
$native = Resolve-Path "$PSScriptRoot\..\..\Native"
$mh = Resolve-Path "$PSScriptRoot\..\..\MVCI\minhook"
$compile = 'cl /nologo /O2 /MT /EHsc /W3 /UNDEBUG /I"{0}" /I"{1}\include" "{2}\Lens.cpp" "{1}\src\buffer.c" "{1}\src\hook.c" "{1}\src\trampoline.c" "{1}\src\hde\hde64.c" /link user32.lib advapi32.lib version.lib' -f $native,$mh,$PSScriptRoot
$root = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName
$name = "LiveALive-Lens-$([guid]::NewGuid())"
$temp = New-Item -ItemType Directory -Path (Join-Path $root $name)
$savedPath = $env:Path
Push-Location -LiteralPath $temp.FullName
try {
    Copy-Item -LiteralPath "$PSScriptRoot\..\LiveALive.Ultrawide.ini" -Destination .\Lens.ini
    $env:Path = "$installer;$savedPath"
    cmd.exe /d /c "`"$setup`" >nul && $compile && .\Lens.exe"
    if ($LASTEXITCODE) { throw 'LIVE A LIVE lens checks or compilation failed.' }
} finally {
    $env:Path = $savedPath
    Pop-Location
    if ($temp.FullName -eq (Join-Path $root $name)) {
        Remove-Item -LiteralPath $temp.FullName -Recurse -Force
    }
}
