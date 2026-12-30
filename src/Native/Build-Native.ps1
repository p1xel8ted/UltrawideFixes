param(
    [Parameter(Mandatory)][string]$Project,
    [ValidateSet('x86','x64')]$Arch = 'x64',
    [string[]]$Sources = @('dllmain.cpp'),
    [string[]]$Libraries = @('version.lib'),
    [string]$Assembly,
    [switch]$Probe,
    [switch]$W4
)
$ErrorActionPreference = 'Stop'
$Project = (Resolve-Path -LiteralPath $Project).Path
$name = "$(Split-Path $Project -Leaf).Ultrawide.asi"
$out = Join-Path $Project bin
$licenses = Join-Path $out Licenses
$notices = 'SafetyHook.txt','Zydis.txt','Zycore.txt'
# Publish the ASI last so a failed rebuild cannot leave yesterday's fix for packaging.
foreach ($file in @("$out\$name","$out\$name.build.json","$licenses\ImGui.txt") + @($notices | ForEach-Object { "$licenses\$_" })) {
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio C++ x86/x64 build tools.' }
$bits = if ($Arch -eq 'x86') { 32 } else { 64 }
$mh = "$Project\minhook"
if (!(Test-Path -LiteralPath $mh)) { $mh = "$PSScriptRoot\..\MVCI\minhook" }
$minhook = '"{0}\src\buffer.c" "{0}\src\hook.c" "{0}\src\trampoline.c" "{0}\src\hde\hde{1}.c"' -f $mh,$bits
$inputs = $Sources | ForEach-Object { '"{0}\{1}"' -f $Project,$_ }
$flags = '/nologo /O2 /MT /EHsc /LD /DNATIVE_CONFIG_MANAGER /I"{0}" /I"{1}\include" /I"{2}"' -f $PSScriptRoot,$mh,$Project
if ($Probe) { $flags += ' /DPROBE' }
$flags += if ($W4) { ' /W4' } else { ' /W3' }
$work = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "Native-$([guid]::NewGuid())")
$oldPath = $env:Path
Push-Location $work.FullName
try {
    $env:Path = "$installer;$oldPath"
    $setup = '"{0}\VC\Auxiliary\Build\vcvars{1}.bat" >nul' -f $vs,$bits
    # Follow active includes through project headers and probe guards.
    # These sentinels exist only on the preprocessing include path.
    New-Item -ItemType Directory -Path detect\safetyhook,detect\Zydis | Out-Null
    Set-Content detect\safetyhook\mid_hook.hpp 'NATIVE_NEEDS_MID'
    Set-Content detect\Zydis\Zydis.h ''
    Set-Content detect\UnrealSlot.h 'NATIVE_NEEDS_SLOT'
    cmd.exe /d /c "$setup && cl $flags /Idetect /P $inputs"
    if ($LASTEXITCODE) { throw 'Could not preprocess native inputs' }
    $code = (Get-Content *.i -Raw) -join [Environment]::NewLine
    if ($code -match '(?im)^#line \d+ "(?![^"]*detect\\+UnrealSlot\.h")[^"]*UnrealSlot\.h"') {
        throw 'Remove the stale UnrealSlot.h from the include path. Only generated readers are supported.'
    }
    $mid = $null
    if ($code -cmatch '(?m)^NATIVE_NEEDS_MID\s*$') {
        $mid = & "$PSScriptRoot\Build-MidHook.ps1" -Arch $Arch
        $flags += " $($mid.ClArgs)"
    }
    if ($code -cmatch '(?m)^NATIVE_NEEDS_SLOT\s*$') {
        python -B "$PSScriptRoot\Unreal\build.py" "$Project\UnrealSlot.json" $work.FullName
        if ($LASTEXITCODE) { throw 'Could not prepare UnrealSlot.h' }
        $flags += ' /I.'
    }

    # Exclude the shared headers' own definitions from the migration report.
    $consumer = ([regex]::Split($code, '(?m)^#line \d+ ') | Where-Object {
        $_.Replace('\\','\').StartsWith('"' + $Project + '\', [StringComparison]::OrdinalIgnoreCase)
    }) -join [Environment]::NewLine
    # Require the actual startup and monitor calls in active project code, not just a header.
    if ($consumer -cnotmatch '\bStartLog\s*\(') {
        throw "$name needs StartLog for loader diagnostics and log recovery"
    }
    if ($consumer -cnotmatch '\b(LogWhatIsLoaded|LogGraphicsLibraries)\s*\(') {
        throw "$name needs a graphics library snapshot via LogWhatIsLoaded or LogGraphicsLibraries"
    }
    $monitor = [regex]::Match($consumer, '\b(WindowMonitor|MonitorTimer)\s+(\w+)\s*[;{]')
    $method = if ($monitor.Groups[1].Value -eq 'MonitorTimer') { 'start' } else { 'report' }
    $receiver = '\b' + [regex]::Escape($monitor.Groups[2].Value) + '\s*\.\s*'
    if (!$monitor.Success -or $consumer -cnotmatch ($receiver + $method + '\s*\(')) {
        throw "$name needs a window monitor and a call to its start or report method"
    }
    if ($method -eq 'start' -and $consumer -cnotmatch ($receiver + 'stop\s*\(')) {
        throw "$name needs to stop the window monitor on dynamic unload"
    }
    $checks = @{
        'FindTargets\s*\(' = 'verified target discovery (NativeFix.h)'
        'InstallFeature\s*\(' = 'dependency preflight and rollback (InstallFeature, Require and Detour)'
        'NativeDisplay::|using namespace NativeDisplay' = 'live layout, input and marker mapping (NativeDisplay.h)'
        '\.report\s*\(' = 'change-only display diagnostics (Diagnostics.report)'
    }
    foreach ($pattern in $checks.Keys) {
        if ($consumer -notmatch $pattern) {
            Write-Warning "$name - review affected features for migration to $($checks[$pattern])"
        }
    }

    $tests = "$PSScriptRoot\tests"
    python -I -B "$PSScriptRoot\Config\schema.py" $Project GameSettings.inc
    if ($LASTEXITCODE) { throw "$name invalid settings schema" }
    $imgui = & "$PSScriptRoot\Build-ImGui.ps1" -Arch $Arch
    $settings = 'cl /nologo /std:c++17 /utf-8 /MT /EHsc /O2 /I. /I"{0}"' -f $imgui.Include
    $check = '{0} /UNDEBUG "{1}\SettingsCheck.cpp" /FeSettingsCheck.exe && .\SettingsCheck.exe' -f $settings,$tests
    $manager = '{0} /c "{1}\Config\Manager.cpp" /FoNativeSettings.obj' -f $settings,$PSScriptRoot
    cmd.exe /d /c "$setup && $check && $manager"
    if ($LASTEXITCODE) { throw "$name configuration manager checks or compilation failed" }
    python -I -B "$tests\test_loader_inventory.py" 2>&1 | ForEach-Object { Write-Host $_ }
    if ($LASTEXITCODE) { throw "$name loader inventory checks failed" }
    python -I -B "$tests\LoaderModules.py" --arch ($Arch.ToLowerInvariant())
    if ($LASTEXITCODE) { throw "$name loader startup checks failed" }
    $features = 'cl /nologo /Od /EHsc /UNDEBUG "{0}\Targets.cpp" "{0}\Features.cpp" {1} /FeFeatures.exe user32.lib version.lib && .\Features.exe' -f $tests,$minhook
    $display = 'cl /nologo /EHsc /UNDEBUG "{0}\DisplayTests.cpp" /FeDisplay.exe && .\Display.exe' -f $tests
    $graphics = 'cl /nologo /EHsc /UNDEBUG "{0}\Graphics.cpp" /FeGraphics.exe && .\Graphics.exe' -f $tests
    $assemble = ''
    $obj = ''
    if ($Assembly) {
        $assemble = 'ml64 /nologo /c /FoSlotSize.obj "{0}\{1}" && ' -f $Project,$Assembly
        $obj = 'SlotSize.obj'
    }
    # Keep D3D11 and the shader compiler out of the game's startup graphics snapshot.
    $delay = 'delayimp.lib /DELAYLOAD:d3d11.dll /DELAYLOAD:d3dcompiler_47.dll'
    cmd.exe /d /c "$setup && $features && $display && $graphics && ${assemble}cl $flags $inputs $minhook $obj NativeSettings.obj $($imgui.ClArgs) /Fe$name /link /NOLOGO user32.lib $Libraries $delay"
    if ($LASTEXITCODE) { throw "$name checks or compilation failed" }
    python -I -B "$tests\Logging.py" --arch ($Arch.ToLowerInvariant())
    if ($LASTEXITCODE) { throw "$name Native log recovery checks failed" }
    New-Item -ItemType Directory -Force $licenses | Out-Null
    Copy-Item -LiteralPath "$mh\LICENSE.txt" -Destination "$licenses\MinHook.txt"
    Copy-Item -LiteralPath "$($imgui.Licenses)\ImGui.txt" -Destination "$licenses\ImGui.txt"
    if ($mid) {
        foreach ($notice in $notices) {
            $source = Get-Item -LiteralPath "$($mid.Licenses)\$notice"
            if (!$source.Length) { throw "Empty notice: $notice" }
            Copy-Item -LiteralPath $source.FullName -Destination $licenses
        }
    }
    @{
        sha256 = (Get-FileHash -LiteralPath "$work\$name").Hash.ToLowerInvariant()
        arch = $Arch.ToLowerInvariant()
        midHook = $null -ne $mid
        imgui = $true
    } | ConvertTo-Json | Set-Content -LiteralPath "$out\$name.build.json" -Encoding ascii
    Move-Item -LiteralPath "$work\$name" -Destination $out
} finally {
    $env:Path = $oldPath
    Pop-Location
    # A compiler helper can briefly retain its working directory. Never mask a build error.
    try { Remove-Item -LiteralPath $work.FullName -Recurse -Force }
    catch {
        Start-Sleep -Milliseconds 300
        Remove-Item -LiteralPath $work.FullName -Recurse -Force -ErrorAction Continue
    }
}
