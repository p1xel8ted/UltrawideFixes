# From a checkout with MSVC and Windows SDK: pwsh -File src/Native/tests/Targets.ps1
$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio C++ x86/x64 build tools.' }
$mh = Resolve-Path "$PSScriptRoot\..\..\MVCI\minhook\src"
$temp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid()))
Push-Location $temp.FullName
$savedPath = $env:Path
try {
    $env:Path = "$installer;$savedPath"
    foreach ($bits in 32,64) {
        $sources = @("$PSScriptRoot\Targets.cpp", "$PSScriptRoot\Features.cpp", "$mh\buffer.c", "$mh\hook.c", "$mh\trampoline.c", "$mh\hde\hde$bits.c") | ForEach-Object { '"' + $_ + '"' }
        cmd /c "`"$vs\VC\Auxiliary\Build\vcvars$bits.bat`" >nul && cl /nologo /EHsc /Od /W3 /UNDEBUG $sources /Fe:tests$bits.exe /link user32.lib version.lib"
        if ($LASTEXITCODE) { throw "Build failed ($bits-bit)" }
        & ".\tests$bits.exe"
        if ($LASTEXITCODE) { throw "Tests failed ($bits-bit)" }
    }
}
finally {
    $env:Path = $savedPath
    Pop-Location
    Remove-Item -LiteralPath $temp.FullName -Recurse -Force
}
