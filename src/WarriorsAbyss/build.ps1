# Builds the 64-bit .asi into bin\.
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$out = Join-Path $PSScriptRoot 'bin'
New-Item -ItemType Directory -Force $out | Out-Null
$sources = "`"$PSScriptRoot\dllmain.cpp`" `"$PSScriptRoot\minhook\src\buffer.c`" `"$PSScriptRoot\minhook\src\hook.c`" `"$PSScriptRoot\minhook\src\trampoline.c`" `"$PSScriptRoot\minhook\src\hde\hde64.c`""
$assemble = "ml64 /nologo /c /Fo`"$out\SlotSize.obj`" `"$PSScriptRoot\SlotSize.asm`""
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>nul && $assemble && cl /nologo /O2 /MT /W3 /EHsc /LD $sources `"$out\SlotSize.obj`" /Fo`"$out\\`" /Fe`"$out\WarriorsAbyss.Ultrawide.asi`" /link /NOLOGO user32.lib advapi32.lib version.lib"
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
Remove-Item "$out\*.obj", "$out\*.lib", "$out\*.exp" -ErrorAction SilentlyContinue
