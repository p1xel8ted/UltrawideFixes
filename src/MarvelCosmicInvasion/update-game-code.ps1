# Refreshes this game's references and decompiled source. The game is FNA on .NET Framework, not
# Unity, so the shared script doesn't fit: there is no Managed folder and the game code is Game.exe.
#   1. runs NStrip on each .NET file in the game folder (publicize only, method bodies kept)
#   2. replaces the files in libs/ with the fresh output
#   3. re-decompiles Game, ParisEngine and ParisSerializers into libs/game_code/<AssemblyName>/
#
# Run it from this folder after a game update. The game path comes from Environment.props.
# Needs ilspycmd: dotnet tool install -g ilspycmd

param(
    [string]$NStrip = 'G:\Work\Scripts\Games\Assembly Tools\NStrip.exe',
    [string[]]$Decompile = @('Game', 'ParisEngine', 'ParisSerializers')
)

$ErrorActionPreference = 'Stop'

$libs    = Join-Path $PSScriptRoot 'libs'
$outRoot = Join-Path $libs 'game_code'
$project = Join-Path $PSScriptRoot 'MarvelCosmicInvasion\MarvelCosmicInvasion.csproj'

[Console]::OutputEncoding = [Text.Encoding]::UTF8
$gamePath = (& dotnet msbuild $project -getProperty:GamePath -nologo | Select-Object -Last 1).Trim()
if (-not (Test-Path -LiteralPath (Join-Path $gamePath 'Game.exe'))) { throw "Game.exe not found in $gamePath" }
if (-not (Test-Path -LiteralPath $NStrip -PathType Leaf)) { throw "NStrip.exe not found at $NStrip" }
if (-not (Get-Command ilspycmd -ErrorAction SilentlyContinue)) { throw "ilspycmd not found. Run: dotnet tool install -g ilspycmd" }

# The .NET files in the game folder. The native DLLs beside them are skipped, and so are the
# game's own launcher and the BepInEx one.
$managed = Get-ChildItem -LiteralPath $gamePath -File | Where-Object {
    $_.Extension -in '.dll', '.exe' -and $_.Name -notin 'Launcher.exe', 'BepInEx.NET.Framework.Launcher.exe'
} | Where-Object {
    try { [Reflection.AssemblyName]::GetAssemblyName($_.FullName) | Out-Null; $true } catch { $false }
}
if ($managed.Name -notcontains 'Game.exe') { throw "Game.exe did not load as a .NET assembly." }

# Strip into a fresh temp folder so a failed run never touches libs/.
$stripOut = Join-Path ([IO.Path]::GetTempPath()) ('game-strip-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $stripOut | Out-Null
try {
    foreach ($file in $managed) {
        Write-Host "Stripping $($file.Name)" -ForegroundColor Cyan
        & $NStrip -p -n -cg -cg-exclude-events --remove-readonly $file.FullName (Join-Path $stripOut $file.Name) | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "NStrip failed on $($file.Name) (exit $LASTEXITCODE)" }
    }

    New-Item -ItemType Directory -Force -Path $libs | Out-Null
    Get-ChildItem -LiteralPath $libs -Force | Where-Object Name -ne 'game_code' | Remove-Item -Recurse -Force
    Get-ChildItem -LiteralPath $stripOut -Force | Move-Item -Destination $libs -Force
} finally {
    if (Test-Path -LiteralPath $stripOut) { Remove-Item -LiteralPath $stripOut -Recurse -Force }
}

New-Item -ItemType Directory -Force -Path $outRoot | Out-Null
Get-ChildItem -LiteralPath $outRoot -Directory | Remove-Item -Recurse -Force

foreach ($name in $Decompile) {
    $source = Get-ChildItem -LiteralPath $libs -File | Where-Object BaseName -eq $name | Select-Object -First 1
    if (-not $source) { throw "$name missing from $libs after strip" }
    Write-Host "Decompiling $($source.Name)"
    & ilspycmd --nested-directories -p -o (Join-Path $outRoot $name) $source.FullName 2>&1 | Out-Null
    # Exit 70 means a few methods couldn't be decompiled; the rest is written with error text in their place.
    if ($LASTEXITCODE -eq 70) { Write-Host "  some methods failed to decompile, the rest was written" -ForegroundColor Yellow; continue }
    if ($LASTEXITCODE -ne 0) { throw "ilspycmd failed on $name (exit $LASTEXITCODE)" }
}

$count = @(Get-ChildItem -LiteralPath $outRoot -Recurse -Filter *.cs -File).Count
Write-Host "Done. $($managed.Count) files stripped, $count source files." -ForegroundColor Green

$menuChecks = Join-Path $PSScriptRoot '../../tests/SavedResolution/Register-Menus.ps1'
if (Test-Path -LiteralPath $menuChecks) { & $menuChecks -GameDir $PSScriptRoot }
