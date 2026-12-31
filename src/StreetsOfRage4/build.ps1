$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\..\Native\Build-Native.ps1" -Project $PSScriptRoot -Arch x64

# The game needs its own loader. See Loader\xinput1_4.cpp for why.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$source = "$PSScriptRoot\Loader"
$objects = "$PSScriptRoot\obj"
New-Item -ItemType Directory -Force $objects | Out-Null
Push-Location $objects
try {
    cmd.exe /d /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cl /nologo /O2 /MT /W4 /LD `"$source\xinput1_4.cpp`" /link /NOLOGO /DEF:`"$source\xinput1_4.def`" /OUT:xinput1_4.dll"
    if ($LASTEXITCODE) { throw 'The loader did not compile' }
    python -B "$source\check.py" xinput1_4.dll
    if ($LASTEXITCODE) { throw 'The loader does not match Windows XInput' }
    Move-Item -Force xinput1_4.dll "$PSScriptRoot\bin\"
} finally { Pop-Location }
