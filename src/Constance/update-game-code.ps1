# Refreshes the game references and the decompiled source in one pass:
#   1. runs NStrip on the game's Managed folder (publicize only, method bodies kept)
#   2. replaces the DLLs in libs/ with the fresh output
#   3. re-decompiles the game assemblies into libs/game_code/<AssemblyName>/
#
# Needs ilspycmd: dotnet tool install -g ilspycmd
#
# Kept across the wipe: libs/game_code (and the libs/game_code/CLAUDE.md inside it).
#
# Every DLL in libs/ gets decompiled. Pass -Assemblies to narrow it, e.g.
#   .\update-game-code.ps1 -Assemblies Assembly-CSharp,Assembly-CSharp-firstpass

param(
    [string]$ManagedPath = 'E:\SteamLibrary\steamapps\common\Constance\CONSTANCE_Data\Managed',
    [string]$NStrip = 'G:\ProtonDrive\My files\Development\NStrip.exe',
    [string[]]$Assemblies = @(),
    [int]$MinAssemblies = 50
)

$ErrorActionPreference = 'Stop'

$root    = $PSScriptRoot
$libs    = Join-Path $root 'libs'
$outRoot = Join-Path $libs 'game_code'

# Things in libs/ that NStrip cannot put back.
$keep = @('game_code')

if (-not (Test-Path $ManagedPath -PathType Container)) { throw "Managed folder not found at $ManagedPath" }
if (-not (Test-Path $NStrip -PathType Leaf)) { throw "NStrip.exe not found at $NStrip" }
if (-not (Get-Command ilspycmd -ErrorAction SilentlyContinue)) {
    throw "ilspycmd not found. Run: dotnet tool install -g ilspycmd"
}

# Strip into a fresh temp folder so a failed run never touches libs/.
$stripOut = Join-Path ([IO.Path]::GetTempPath()) ('constance-strip-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force $libs | Out-Null
New-Item -ItemType Directory $stripOut | Out-Null

try {
    # Same flags and exclusions as the workspace strip.bat, but here the exit code is checked.
    Write-Host "Stripping $ManagedPath" -ForegroundColor Cyan
    & $NStrip -p -n -cg -cg-exclude-events --remove-readonly $ManagedPath $stripOut
    if ($LASTEXITCODE -ne 0) { throw "NStrip failed (exit $LASTEXITCODE)" }

    Get-ChildItem $stripOut -File |
        Where-Object { $_.Name -in @('0Harmony.dll', 'netstandard.dll', 'mscorlib.dll') -or $_.Name -like 'System.*' } |
        Remove-Item -Force

    $stripped = @(Get-ChildItem $stripOut -Filter *.dll -File)
    if ($stripped.Count -lt $MinAssemblies) {
        throw "Only $($stripped.Count) DLLs in $stripOut, expected at least $MinAssemblies. Stopping before anything is deleted."
    }
    Write-Host "$($stripped.Count) assemblies stripped." -ForegroundColor Green

    # Clear out the old references so DLLs the devs dropped don't survive.
    Write-Host "Replacing $libs" -ForegroundColor Cyan
    Get-ChildItem $libs -Force | Where-Object { $keep -notcontains $_.Name } | Remove-Item -Recurse -Force
    Get-ChildItem $stripOut -Force | Move-Item -Destination $libs -Force
} finally {
    if (Test-Path $stripOut) { Remove-Item $stripOut -Recurse -Force }
}

if ($Assemblies.Count -eq 0) {
    $Assemblies = Get-ChildItem $libs -Filter *.dll -File | ForEach-Object { $_.BaseName }
}
foreach ($name in $Assemblies) {
    if (-not (Test-Path (Join-Path $libs "$name.dll"))) { throw "$name.dll missing from $libs after strip" }
}

# Drop the old decompiled tree so removed or renamed types don't linger.
Write-Host "Clearing $outRoot" -ForegroundColor Cyan
New-Item -ItemType Directory -Force $outRoot | Out-Null
Get-ChildItem $outRoot -Directory | Remove-Item -Recurse -Force

$i = 0
$partial = @()
foreach ($name in $Assemblies) {
    $i++
    $dest = Join-Path $outRoot $name
    Write-Host ("[{0}/{1}] {2}" -f $i, $Assemblies.Count, $name)
    & ilspycmd --nested-directories -p -o $dest (Join-Path $libs "$name.dll") 2>&1 | Out-Null
    # Exit 70 means a few methods couldn't be decompiled; the rest is written with error text in their place.
    if ($LASTEXITCODE -eq 70) {
        Write-Host "  some methods failed to decompile, the rest was written" -ForegroundColor Yellow
        $partial += $name
        continue
    }
    if ($LASTEXITCODE -ne 0) { throw "ilspycmd failed on $name (exit $LASTEXITCODE)" }
}

$count = @(Get-ChildItem $outRoot -Recurse -Filter *.cs -File).Count
Write-Host ""
Write-Host "Done. $($Assemblies.Count) assemblies decompiled, $count source files." -ForegroundColor Green
if ($partial.Count -gt 0) {
    Write-Host "Some methods failed in: $($partial -join ', ')" -ForegroundColor Yellow
}
