param([ValidateSet('x64','x86')][string[]]$Arch = @('x64','x86'))
$ErrorActionPreference = 'Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install MSVC x86/x64 build tools.' }
$mh = (Resolve-Path "$PSScriptRoot\..\..\MVCI\minhook").Path
foreach ($cpu in $Arch) {
    $mid = & "$PSScriptRoot\..\Build-MidHook.ps1" -Arch $cpu
    foreach ($name in 'SafetyHook','Zydis','Zycore') {
        if (!(Get-Item "$($mid.Licenses)\$name.txt").Length) { throw "Missing $name license" }
    }
    $dir = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "MidHook-$cpu-$([guid]::NewGuid())")
    Push-Location $dir.FullName
    $oldPath = $env:Path
    try {
        $env:Path = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$oldPath"
        $asm, $hde = if ($cpu -eq 'x64') { 'ml64', 'hde64' } else { 'ml /safeseh', 'hde32' }
        $sources = '"{0}\src\buffer.c" "{0}\src\hook.c" "{0}\src\trampoline.c" "{0}\src\hde\{1}.c"' -f $mh,$hde
        cmd.exe /d /c "`"$vs\VC\Auxiliary\Build\vcvarsall.bat`" $cpu >nul && $asm /nologo /c /FoArithmetic.obj `"$PSScriptRoot\MidHook.asm`" && cl /nologo /O2 /EHsc /MT /I`"$mh\include`" `"$PSScriptRoot\MidHook.cpp`" Arithmetic.obj $sources $($mid.ClArgs) version.lib user32.lib /FeFixture.exe"
        if ($LASTEXITCODE) { throw "$cpu fixture build failed" }
        & .\Fixture.exe
        if ($LASTEXITCODE) { throw "$cpu fixture failed ($LASTEXITCODE)" }
        $log = Get-Content test.log -Raw
        if ($log -notmatch 'at \+0x[\dA-F]+ removed' -or $log -match '[A-Za-z]:\\|0x[0-9a-f]{9}') {
            throw 'Missing relative removal log or unexpected path/address'
        }
        Write-Host "$cpu passed"
    } finally {
        $env:Path = $oldPath
        Pop-Location
    }
}
