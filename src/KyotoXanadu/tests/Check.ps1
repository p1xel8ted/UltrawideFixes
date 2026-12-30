$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio x64 build tools.' }
$src = (Resolve-Path "$PSScriptRoot\..\..").Path
$temp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "KyotoXanadu-$([guid]::NewGuid())")
$saved = $env:Path
Push-Location $temp.FullName
try {
    $env:Path = "$installer;$saved"
    $build = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul && cl /nologo /EHsc /O2 /UNDEBUG /I"{1}\Native" /I"{1}\MVCI\minhook\include" "{2}\Check.cpp" /link user32.lib version.lib' -f $vs,$src,$PSScriptRoot
    cmd.exe /d /c $build
    if ($LASTEXITCODE) { throw 'Kyoto XANADU checks did not compile' }
    & .\Check.exe
    if ($LASTEXITCODE) { throw 'Kyoto XANADU checks failed' }
} finally {
    $env:Path = $saved
    Pop-Location
    if ($temp.Parent.FullName -eq (Resolve-Path $env:TEMP).Path -and $temp.Name -match '^KyotoXanadu-[0-9a-f-]{36}$') {
        try { Remove-Item -LiteralPath $temp.FullName -Recurse -Force }
        catch [System.IO.IOException] {
            Start-Sleep -Milliseconds 500
            if (Test-Path -LiteralPath $temp.FullName) {
                Remove-Item -LiteralPath $temp.FullName -Recurse -Force
            }
        }
    }
}
