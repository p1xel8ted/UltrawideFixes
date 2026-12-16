# Builds the 64-bit .asi into bin\.
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$out = Join-Path $PSScriptRoot 'bin'
New-Item -ItemType Directory -Force $out | Out-Null
$sources = "`"$PSScriptRoot\dllmain.cpp`" `"$PSScriptRoot\..\MVCI\minhook\src\buffer.c`" `"$PSScriptRoot\..\MVCI\minhook\src\hook.c`" `"$PSScriptRoot\..\MVCI\minhook\src\trampoline.c`" `"$PSScriptRoot\..\MVCI\minhook\src\hde\hde64.c`""
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>nul && cl /nologo /O2 /MT /W3 /EHsc /LD $sources /Fo`"$out\\`" /Fe`"$out\Kena.Ultrawide.asi`" /link /NOLOGO user32.lib advapi32.lib version.lib"
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
Remove-Item "$out\*.obj", "$out\*.lib", "$out\*.exp" -ErrorAction Ignore
Get-FileHash "$out\Kena.Ultrawide.asi"
