# Refreshes one game's references and decompiled source in one pass:
#   1. runs NStrip on the game's Managed folder (publicize only, method bodies kept)
#   2. replaces the DLLs in <game>/libs/ with the fresh output
#   3. re-decompiles the game assemblies into <game>/libs/game_code/<AssemblyName>/
#
# Mono games only. IL2CPP games have no method bodies to decompile.
#
# Run it from a game folder, or name the folder:
#   ..\update-game-code.ps1
#   .\update-game-code.ps1 Constance
#
# The Managed path comes from the game's Environment.props.
# Needs ilspycmd: dotnet tool install -g ilspycmd
#
# Kept across the wipe: libs/game_code.
#
# Every DLL in libs/ gets decompiled. Pass -Assemblies to narrow it, e.g.
#   ..\update-game-code.ps1 -Assemblies Assembly-CSharp,Assembly-CSharp-firstpass
# With -Assemblies only those folders in libs/game_code are replaced.

param(
    [string]$Game = '',
    [string]$ManagedPath = '',
    [string]$NStrip = 'G:\Work\Scripts\Games\Assembly Tools\NStrip.exe',
    [string[]]$Assemblies = @(),
    [int]$MinAssemblies = 50
)

$ErrorActionPreference = 'Stop'

if ($Game) {
    $root = Join-Path $PSScriptRoot $Game
} else {
    $root = (Get-Location).Path
}
$root = [IO.Path]::GetFullPath($root)
if ((Split-Path $root -Parent) -ne $PSScriptRoot -or -not (Test-Path -LiteralPath $root -PathType Container)) {
    throw "Run this from a game folder under $PSScriptRoot, or pass the folder name."
}

# A game with its own script has a layout this one doesn't know about (Nine Sols).
if (Test-Path -LiteralPath (Join-Path $root 'update-game-code.ps1')) {
    throw "$(Split-Path $root -Leaf) has its own update-game-code.ps1. Run that one."
}

$libs    = [IO.Path]::GetFullPath((Join-Path $root 'libs'))
$outRoot = [IO.Path]::GetFullPath((Join-Path $libs 'game_code'))

# Things in libs/ that NStrip cannot put back.
$keep = @('game_code')

if (-not $ManagedPath) {
    $envProps = @(Get-ChildItem -LiteralPath $root -Directory | ForEach-Object { Join-Path $_.FullName 'Environment.props' } | Where-Object { Test-Path -LiteralPath $_ })
    if ($envProps.Count -eq 0) { throw "No Environment.props found in a project folder under $root" }
    $project = @(Get-ChildItem -LiteralPath (Split-Path $envProps[0] -Parent) -Filter *.csproj -File)
    if ($project.Count -eq 0) { throw "No project file next to $($envProps[0])" }
    # dotnet prints UTF-8; without this a path like "Darkest Dungeon® II" comes back mangled.
    [Console]::OutputEncoding = [Text.Encoding]::UTF8
    $ManagedPath = (& dotnet msbuild $project[0].FullName -getProperty:ManagedPath -nologo | Select-Object -Last 1).Trim()
}

if (-not (Test-Path -LiteralPath $ManagedPath -PathType Container)) { throw "Managed folder not found at $ManagedPath" }
if (-not (Test-Path -LiteralPath $NStrip -PathType Leaf)) { throw "NStrip.exe not found at $NStrip" }
if (-not (Get-Command ilspycmd -ErrorAction SilentlyContinue)) {
    throw "ilspycmd not found. Run: dotnet tool install -g ilspycmd"
}

# Plain assembly names only, so nothing outside libs/game_code can be cleared.
function Assert-AssemblyName([string]$name) {
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9 ._@-]*$' -or $name -match '\.\.') {
        throw "'$name' is not a plain assembly name"
    }
}
foreach ($name in $Assemblies) {
    Assert-AssemblyName $name
    if (-not (Test-Path -LiteralPath (Join-Path $ManagedPath "$name.dll") -PathType Leaf)) { throw "$name.dll not found in $ManagedPath" }
}

& "$PSScriptRoot\Invoke-UnityChecks.ps1" -ManagedPath $ManagedPath

# Strip into a fresh temp folder so a failed run never touches libs/.
$stripOut = Join-Path ([IO.Path]::GetTempPath()) ('game-strip-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force -Path $libs | Out-Null
New-Item -ItemType Directory -Path $stripOut | Out-Null

try {
    # Same flags and exclusions as the workspace strip.bat, but here the exit code is checked.
    Write-Host "Stripping $ManagedPath" -ForegroundColor Cyan
    & $NStrip -p -n -cg -cg-exclude-events --remove-readonly $ManagedPath $stripOut
    if ($LASTEXITCODE -ne 0) { throw "NStrip failed (exit $LASTEXITCODE)" }

    Get-ChildItem -LiteralPath $stripOut -File |
        Where-Object { $_.Name -in @('0Harmony.dll', 'netstandard.dll', 'mscorlib.dll') -or $_.Name -like 'System.*' } |
        Remove-Item -Force

    $stripped = @(Get-ChildItem -LiteralPath $stripOut -Filter *.dll -File)
    if ($stripped.Count -lt $MinAssemblies) {
        throw "Only $($stripped.Count) DLLs in $stripOut, expected at least $MinAssemblies. Stopping before anything is deleted."
    }
    Write-Host "$($stripped.Count) assemblies stripped." -ForegroundColor Green

    # Clear out the old references so DLLs the devs dropped don't survive.
    Write-Host "Replacing $libs" -ForegroundColor Cyan
    Get-ChildItem -LiteralPath $libs -Force | Where-Object { $keep -notcontains $_.Name } | Remove-Item -Recurse -Force
    Get-ChildItem -LiteralPath $stripOut -Force | Move-Item -Destination $libs -Force
} finally {
    if (Test-Path -LiteralPath $stripOut) { Remove-Item -LiteralPath $stripOut -Recurse -Force }
}

$decompileAll = $Assemblies.Count -eq 0
if ($decompileAll) {
    $Assemblies = Get-ChildItem -LiteralPath $libs -Filter *.dll -File | ForEach-Object { $_.BaseName }
}

# Check every output folder before deleting any of them.
$jobs = foreach ($name in $Assemblies) {
    Assert-AssemblyName $name
    $dll = Join-Path $libs "$name.dll"
    if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) { throw "$name.dll missing from $libs after strip" }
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

$menuChecks = Join-Path $PSScriptRoot '../tests/SavedResolution/Register-Menus.ps1'
if (Test-Path -LiteralPath $menuChecks) { & $menuChecks -GameDir $root }
