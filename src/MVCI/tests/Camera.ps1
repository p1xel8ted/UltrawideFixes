$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$setup = "$vs\VC\Auxiliary\Build\vcvars64.bat"
$mh = Resolve-Path "$PSScriptRoot\..\minhook\src"
$compile = 'cl /nologo /O2 /MT /EHsc /W3 "{0}\Camera.cpp" "{1}\buffer.c" "{1}\hook.c" "{1}\trampoline.c" "{1}\hde\hde64.c" /link user32.lib advapi32.lib version.lib' -f $PSScriptRoot,$mh
$temp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "MVCI-Camera-$([guid]::NewGuid())")
$savedPath = $env:Path
Push-Location $temp.FullName
try {
    $env:Path = "$installer;$savedPath"
    cmd.exe /d /c "`"$setup`" >nul && $compile && .\Camera.exe"
    if ($LASTEXITCODE) { throw 'MVCI camera checks or compilation failed.' }
} finally {
    $env:Path = $savedPath
    Pop-Location
    Remove-Item -LiteralPath $temp.FullName -Recurse -Force
}
