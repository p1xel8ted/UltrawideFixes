#requires -Version 7.2
<#
.SYNOPSIS
Find catalogue projects in Steam libraries without loading plugins or changing games.
#>
param(
    [string[]] $Library,
    [string] $RegistryFile
)
$ErrorActionPreference = 'Stop'
if (!$Library) {
    $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam').SteamPath
    $Library = @($steam) + @(Get-Content -LiteralPath "$steam/steamapps/libraryfolders.vdf" | ForEach-Object {
        if ($_ -match '^\s*"path"\s+"([^"]+)"') { $Matches[1].Replace('\\','\') }
    })
}
if (!$RegistryFile) {
    $registry = Invoke-RestMethod 'https://www.p1xel8ted.dev/UltrawideFixes/project-registry.json' -MaximumRedirection 0 -TimeoutSec 30
} else {
    $registry = Get-Content -Raw -LiteralPath $RegistryFile | ConvertFrom-Json
}
if ($registry.schemaVersion -ne 1) { throw 'Unsupported catalogue.' }

function Get-ProjectNameKey([string] $Name) {
    $Name.ToLowerInvariant() -replace '[^a-z0-9]', ''
}

function Get-ProjectVersionState([string] $Installed, [string] $Published) {
    $versions = @()
    foreach ($value in @($Installed,$Published)) {
        if ($value -notmatch '^\d+(\.\d+){1,3}$') { return 'Unknown version' }
        $parts = $value.Split('.')
        $v = [version]::new()
        if (![version]::TryParse(($value + '.0' * (4-$parts.Length)), [ref]$v)) { return 'Unknown version' }
        $versions += $v
    }
    if ($versions[0] -lt $versions[1]) { return 'Older' }
    if ($versions[0] -gt $versions[1]) { return 'Newer' }
    'Current'
}

$projects = $registry.projects.PSObject.Properties.Value | Where-Object {
    $_.steam -and $_.kind -in 'mod','fix' -and $_.status -in 'listed','external'
} | Group-Object -Property steam -AsHashTable -AsString
$visited = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($root in $Library) {
    $apps = [IO.Path]::GetFullPath((Join-Path $root 'steamapps'))
    if (!$visited.Add($apps) -or !(Test-Path -LiteralPath $apps -PathType Container)) { continue }
    foreach ($manifest in Get-ChildItem -LiteralPath $apps -Filter 'appmanifest_*.acf' -File) {
        if ($manifest.Name -notmatch '^appmanifest_(\d+)\.acf$') { continue }
        $id = $Matches[1]
        if (!$projects.ContainsKey($id)) { continue }
        $acf = Get-Content -Raw -LiteralPath $manifest.FullName
        if ($acf -notmatch '"appid"\s+"(\d+)"' -or $Matches[1] -ne $id) { continue }
        if ($acf -notmatch '"installdir"\s+"([^"\\/:]+)"' -or $Matches[1] -in '.', '..') { continue }
        $folder = Join-Path $apps "common/$($Matches[1])"
        if (!(Test-Path -LiteralPath $folder -PathType Container)) { continue }
        $plugins = foreach ($sub in 'BepInEx/plugins','Mods','.') {
            $path = Join-Path $folder $sub
            if (!(Test-Path -LiteralPath $path -PathType Container)) { continue }
            $pattern = if ($sub -eq '.') { '*.asi' } else { '*.dll' }
            $loader = switch ($sub) { '.' {'ASI'} 'Mods' {'MelonLoader'} default {'BepInEx'} }
            foreach ($file in Get-ChildItem -LiteralPath $path -Filter $pattern -File -Recurse:($sub -ne '.') -ErrorAction SilentlyContinue) {
                $base = $file.BaseName -replace '\s*\((Steam|GamePass|BepInEx|MelonLoader)\)$',''
                [pscustomobject]@{ Key=Get-ProjectNameKey $base; File=$file; Loader=$loader }
            }
        }
        foreach ($project in $projects[$id]) {
            $page = $registry.pages.($project.pages[0])
            if (!$page) { continue }
            $names = if ($project.kind -eq 'fix') {
                (Get-ProjectNameKey $project.game) + 'ultrawide'
                (Get-ProjectNameKey $project.pages[0]) + 'ultrawide'
            } else { Get-ProjectNameKey $project.name }
            $versions = @($page.packages | ForEach-Object { $_.version } | Where-Object { $_ } | Sort-Object -Unique)
            if ($page.version) { $versions = @($page.version) }
            $published = $versions -join ' / '
            $found = @($plugins | Where-Object { $_.Key -and $_.Key -in $names })
            if ($project.name -match '\bBepInEx 5 Pack\b') {
                $core = Join-Path $folder 'BepInEx/core/BepInEx.dll'
                if (Test-Path -LiteralPath $core -PathType Leaf) {
                    $found = @([pscustomobject]@{File=Get-Item -LiteralPath $core;Loader='BepInEx'})
                    # A package revision can differ from the loader embedded in it.
                    $published = $null
                }
            }
            $state = 'No matching file'
            $version = $null
            if ($found.Count -gt 1) { $state = 'Multiple matches' }
            elseif ($found.Count -eq 1) {
                $version = $found[0].File.VersionInfo.FileVersion
                $state = if (!$published -and $project.name -match '\bBepInEx 5 Pack\b') { 'Loader only' }
                    elseif (!([string]$project.loader).StartsWith($found[0].Loader)) { 'Check loader' }
                    else { Get-ProjectVersionState $version $published }
            }
            [pscustomobject]@{
                Game=$project.game
                Project=if ($project.kind -eq 'fix') {'Ultrawide fix'} else {$project.name}
                Status=$state
                Installed=$version
                Published=$published
                Files=$found.File.Name -join ', '
                SteamId=$id
                Url=$page.url
            }
        }
    }
}
