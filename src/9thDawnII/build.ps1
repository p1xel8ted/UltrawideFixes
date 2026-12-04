# Builds the 32-bit .asi into bin\.
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$out = Join-Path $PSScriptRoot 'bin'
New-Item -ItemType Directory -Force $out | Out-Null
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars32.bat`" >nul 2>nul && cl /nologo /O2 /MT /W4 /EHsc /LD `"$PSScriptRoot\dllmain.cpp`" /Fo`"$out\\`" /Fe`"$out\9thDawnII.Ultrawide.asi`" /link /NOLOGO user32.lib"
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
Remove-Item "$out\*.obj", "$out\*.lib", "$out\*.exp" -ErrorAction SilentlyContinue
