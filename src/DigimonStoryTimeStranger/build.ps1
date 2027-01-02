$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$temp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "DigimonChecks-$([guid]::NewGuid())")
Push-Location $temp
try {
    $setup = 'set "PATH={0};%PATH%" && "{1}\VC\Auxiliary\Build\vcvars64.bat" >nul' -f $installer,$vs
    $mh = "$PSScriptRoot\..\MVCI\minhook\src"
    $hooks = '"{0}\buffer.c" "{0}\hook.c" "{0}\trampoline.c" "{0}\hde\hde64.c"' -f $mh
    $check = 'cl /nologo /std:c++17 /O2 /EHsc /I"{0}\..\Native" /I"{0}\..\MVCI\minhook\include" "{0}\tests\Checks.cpp" {1} /FeChecks.exe user32.lib version.lib' -f $PSScriptRoot,$hooks
    cmd.exe /d /c "$setup && $check && .\Checks.exe"
    if ($LASTEXITCODE) { throw 'Digimon regression checks failed.' }
}
finally {
    Pop-Location
    Remove-Item -LiteralPath $temp.FullName -Recurse -Force
}
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Arch x64
