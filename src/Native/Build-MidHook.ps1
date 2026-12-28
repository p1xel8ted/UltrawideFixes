# Called only by builds that include NativeMidHook.h.
[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('x64','x86')][string]$Arch)
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot 'MidHook'
$key = (Get-FileHash "$source\CMakeLists.txt").Hash.Substring(0,16)
$build = Join-Path $env:LOCALAPPDATA "UltrawideFixes\MidHook\$key\$Arch"
$platform = if ($Arch -eq 'x86') { 'Win32' } else { 'x64' }
$mutex = [Threading.Mutex]::new($false, "Local\NativeMidHook-$key-$Arch")
try {
    try { $null = $mutex.WaitOne() } catch [Threading.AbandonedMutexException] {}
    try {
        $outputs = 'lib\safetyhook.lib','lib\Zydis.lib','lib\Zycore.lib','include\safetyhook\mid_hook.hpp',
            'include\Zydis\Zydis.h','include\Zycore\Types.h','Licenses\SafetyHook.txt','Licenses\Zydis.txt','Licenses\Zycore.txt'
        if ($outputs | Where-Object { !(Test-Path "$build\$_" -PathType Leaf) }) {
            & cmake -S $source -B $build -A $platform | Out-Host
            if ($LASTEXITCODE) { throw 'SafetyHook setup failed. Check CMake 3.28+, Visual Studio C++ and download access.' }
            & cmake --build $build --config Release --target safetyhook --parallel | Out-Host
            if ($LASTEXITCODE) { throw 'SafetyHook build failed.' }
            foreach ($file in $outputs) { $null = Get-Item "$build\$file" }
        }
    } finally { $mutex.ReleaseMutex() }
} finally { $mutex.Dispose() }

$flags = '/std:c++latest /DZYDIS_STATIC_BUILD /DZYCORE_STATIC_BUILD /I"{0}\include" "{0}\lib\safetyhook.lib" "{0}\lib\Zydis.lib" "{0}\lib\Zycore.lib"' -f $build
[pscustomobject]@{ ClArgs = $flags; Licenses = "$build\Licenses" }
