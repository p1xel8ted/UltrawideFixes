# Refreshes the game references and the decompiled source in one pass:
#   1. runs NStrip on the Steam Managed folder into NineSols/libs/Steam (publicize only, method bodies kept)
#   2. runs NStrip on the GamePass Managed folder into NineSols/libs/GamePass
#   3. copies Steam's engine and framework DLLs into libs/unstripped (next to the .sln) for the GamePass release
#   4. re-decompiles the Steam game assemblies into libs/game_code/<AssemblyName>/ (next to the .sln)
#
# GamePass ships stripped Unity and framework DLLs, so its release packs Steam's copies in an
# unstripped folder and doorstop_config.ini points dll_search_path_override at it. The game's
# own assemblies (Assembly-CSharp etc.) still load from GamePass.
#
# Needs ilspycmd: dotnet tool install -g ilspycmd
#
# Every Steam DLL gets decompiled. Pass -Assemblies to narrow it, e.g.
#   .\update-game-code.ps1 -Assemblies Assembly-CSharp,rcg.rcgmakercore.Runtime
# With -Assemblies only those folders in libs/game_code are replaced.
# Pass -SkipGamePass when the GamePass copy isn't installed.

param(
    [string]$SteamManaged = 'E:\SteamLibrary\steamapps\common\Nine Sols\NineSols_Data\Managed',
    [string]$GamePassManaged = 'F:\Games\GamePass\Nine Sols\Content\NineSols_Data\Managed',
    [string]$NStrip = 'G:\Work\Scripts\Games\Assembly Tools\NStrip.exe',
    [string[]]$Assemblies = @(),
    [switch]$SkipGamePass,
    [int]$MinAssemblies = 100
)

$ErrorActionPreference = 'Stop'

$root       = $PSScriptRoot
# Build references live in the project folder. The decompiled source and the unstripped DLLs
# stay outside it, or the project would try to compile every decompiled .cs file.
$refsRoot   = [IO.Path]::GetFullPath((Join-Path $root 'NineSols\libs'))
$steamLibs  = Join-Path $refsRoot 'Steam'
$gpLibs     = Join-Path $refsRoot 'GamePass'
$extraRoot  = [IO.Path]::GetFullPath((Join-Path $root 'libs'))
$unstripped = Join-Path $extraRoot 'unstripped'
$outRoot    = [IO.Path]::GetFullPath((Join-Path $extraRoot 'game_code'))

# Engine and framework DLLs that GamePass ships stripped.
$unstrippedPattern = '^(UnityEngine|Unity\.|System|mscorlib|netstandard|Mono\.)'

if (-not (Test-Path -LiteralPath $SteamManaged -PathType Container)) { throw "Steam Managed folder not found at $SteamManaged" }
if (-not $SkipGamePass -and -not (Test-Path -LiteralPath $GamePassManaged -PathType Container)) {
    throw "GamePass Managed folder not found at $GamePassManaged (use -SkipGamePass to leave libs/GamePass alone)"
}
if (-not (Test-Path -LiteralPath $NStrip -PathType Leaf)) { throw "NStrip.exe not found at $NStrip" }
if (-not (Get-Command ilspycmd -ErrorAction SilentlyContinue)) {
    throw "ilspycmd not found. Run: dotnet tool install -g ilspycmd"
}

# Plain assembly names only, so nothing outside libs/game_code can be cleared.
function Assert-AssemblyName([string]$name) {
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9 ._-]*$' -or $name -match '\.\.') {
        throw "'$name' is not a plain assembly name"
    }
}
foreach ($name in $Assemblies) {
    Assert-AssemblyName $name
    if (-not (Test-Path -LiteralPath (Join-Path $SteamManaged "$name.dll") -PathType Leaf)) { throw "$name.dll not found in $SteamManaged" }
}

# Strips one Managed folder into a temp folder, then swaps it into $dest.
# A failed run never touches $dest.
function Update-References([string]$managed, [string]$dest, [string]$label) {
    $stripOut = Join-Path ([IO.Path]::GetTempPath()) ('ninesols-strip-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
    New-Item -ItemType Directory -Path $stripOut | Out-Null
    try {
        # Same flags and exclusions as the workspace strip.bat, but here the exit code is checked.
        Write-Host "Stripping $label ($managed)" -ForegroundColor Cyan
        & $NStrip -p -n -cg -cg-exclude-events --remove-readonly $managed $stripOut
        if ($LASTEXITCODE -ne 0) { throw "NStrip failed on $label (exit $LASTEXITCODE)" }

        Get-ChildItem -LiteralPath $stripOut -File |
            Where-Object { $_.Name -in @('0Harmony.dll', 'netstandard.dll', 'mscorlib.dll') -or $_.Name -like 'System.*' } |
            Remove-Item -Force

        $stripped = @(Get-ChildItem -LiteralPath $stripOut -Filter *.dll -File)
        if ($stripped.Count -lt $MinAssemblies) {
            throw "Only $($stripped.Count) $label DLLs in $stripOut, expected at least $MinAssemblies. Stopping before anything is deleted."
        }
        Write-Host "$($stripped.Count) $label assemblies stripped." -ForegroundColor Green

        # Clear out the old references so DLLs the devs dropped don't survive.
        Write-Host "Replacing $dest" -ForegroundColor Cyan
        New-Item -ItemType Directory -Force -Path $dest | Out-Null
        Get-ChildItem -LiteralPath $dest -Force | Remove-Item -Recurse -Force
        Get-ChildItem -LiteralPath $stripOut -Force | Move-Item -Destination $dest -Force
    } finally {
        if (Test-Path -LiteralPath $stripOut) { Remove-Item -LiteralPath $stripOut -Recurse -Force }
    }
}

& "$PSScriptRoot\..\Invoke-UnityChecks.ps1" -ManagedPath $SteamManaged
if (!$SkipGamePass) { & "$PSScriptRoot\..\Invoke-UnityChecks.ps1" -ManagedPath $GamePassManaged }

Update-References $SteamManaged $steamLibs 'Steam'
if (-not $SkipGamePass) {
    Update-References $GamePassManaged $gpLibs 'GamePass'
}

# Plain copies, not publicized: these get shipped to players.
$engine = @(Get-ChildItem -LiteralPath $SteamManaged -Filter *.dll -File | Where-Object { $_.Name -match $unstrippedPattern })
if ($engine.Count -lt 50) { throw "Only $($engine.Count) engine DLLs matched in $SteamManaged, expected at least 50." }
Write-Host "Copying $($engine.Count) Steam engine DLLs to $unstripped" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $unstripped | Out-Null
Get-ChildItem -LiteralPath $unstripped -Force | Remove-Item -Recurse -Force
$engine | Copy-Item -Destination $unstripped

$decompileAll = $Assemblies.Count -eq 0
if ($decompileAll) {
    $Assemblies = Get-ChildItem -LiteralPath $steamLibs -Filter *.dll -File | ForEach-Object { $_.BaseName }
}

# Check every output folder before deleting any of them.
$jobs = foreach ($name in $Assemblies) {
    Assert-AssemblyName $name
    $dll = Join-Path $steamLibs "$name.dll"
    if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) { throw "$name.dll missing from $steamLibs after strip" }
    $dest = [IO.Path]::GetFullPath((Join-Path $outRoot $name))
    if (-not $dest.StartsWith($outRoot + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Output for '$name' would land outside $outRoot"
    }
    [pscustomobject]@{ Name = $name; Dll = $dll; Dest = $dest }
}

New-Item -ItemType Directory -Force -Path $outRoot | Out-Null
if ($decompileAll) {
    # Drop the whole old tree so removed or renamed assemblies don't linger.
    Write-Host "Clearing $outRoot" -ForegroundColor Cyan
    Get-ChildItem -LiteralPath $outRoot -Directory | Remove-Item -Recurse -Force
}

$i = 0
$partial = @()
foreach ($job in $jobs) {
    $i++
    Write-Host ("[{0}/{1}] {2}" -f $i, $jobs.Count, $job.Name)
    if (Test-Path -LiteralPath $job.Dest) { Remove-Item -LiteralPath $job.Dest -Recurse -Force }
    & ilspycmd --nested-directories -p -o $job.Dest $job.Dll 2>&1 | Out-Null
    # Exit 70 means a few methods couldn't be decompiled; the rest is written with error text in their place.
    if ($LASTEXITCODE -eq 70) {
        Write-Host "  some methods failed to decompile, the rest was written" -ForegroundColor Yellow
        $partial += $job.Name
        continue
    }
    if ($LASTEXITCODE -ne 0) { throw "ilspycmd failed on $($job.Name) (exit $LASTEXITCODE)" }
}

$count = @(Get-ChildItem -LiteralPath $outRoot -Recurse -Filter *.cs -File).Count
Write-Host ""
Write-Host "Done. $($jobs.Count) assemblies decompiled, $count source files." -ForegroundColor Green
if ($partial.Count -gt 0) {
    Write-Host "Some methods failed in: $($partial -join ', ')" -ForegroundColor Yellow
}

$menuChecks = Join-Path $PSScriptRoot '../../tests/SavedResolution/Register-Menus.ps1'
if (Test-Path -LiteralPath $menuChecks) { & $menuChecks -GameDir $PSScriptRoot }
