# Run with PowerShell 7 and the Visual Studio x64 build tools.
$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x64 build tools.' }
$temp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "warriors-$([guid]::NewGuid())")
Push-Location $temp.FullName
$savedPath = $env:Path
try {
    $env:Path = "$installer;$savedPath"
    $setup = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul' -f $vs
    cmd.exe /d /c "$setup && ml64 /nologo /c `"$PSScriptRoot\..\SlotSize.asm`" && cl /nologo /EHsc /W3 /UNDEBUG `"$PSScriptRoot\Install.cpp`" SlotSize.obj /link user32.lib advapi32.lib version.lib d3d11.lib"
    if ($LASTEXITCODE) { throw 'Installation fixture build failed' }
    & .\Install.exe
    if ($LASTEXITCODE) { throw 'Installation fixture failed' }
}
finally {
    $env:Path = $savedPath
    Pop-Location
    Remove-Item -LiteralPath $temp.FullName -Recurse -Force
}
