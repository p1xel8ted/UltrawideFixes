param([string]$GameExe)
$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio x64 build tools.' }
if ($GameExe) { $GameExe = (Resolve-Path -LiteralPath $GameExe).Path }
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$temp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "FIST-$([guid]::NewGuid())")
Push-Location $temp.FullName
$savedPath = $env:Path
try {
    $env:Path = "$installer;$savedPath"
    $build = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul && cl /nologo /EHsc /O2 /UNDEBUG /I"{1}\Native" /I"{1}\MVCI\minhook\include" "{2}\Check.cpp" /link user32.lib version.lib' -f $vs,$root,$PSScriptRoot
    cmd.exe /d /c $build
    if ($LASTEXITCODE) { throw 'FIST fixture build failed' }
    & .\Check.exe $GameExe
    if ($LASTEXITCODE) { throw 'FIST fixture failed' }
}
finally {
    $env:Path = $savedPath
    Pop-Location
    if ($temp.Parent.FullName -eq (Resolve-Path $env:TEMP).Path -and $temp.Name -match '^FIST-[0-9a-f-]{36}$') {
        Remove-Item -LiteralPath $temp.FullName -Recurse -Force
    }
}
