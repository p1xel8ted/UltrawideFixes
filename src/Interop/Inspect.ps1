# Invoked by Provenance.targets. The game and loader directories are read-only here.
param([ValidateSet('Before','After','Check')] [string] $Phase = $env:UW_Phase)
$ErrorActionPreference = 'Stop'

function Get-Digest([string] $Path) {
    $file = Get-Item -LiteralPath $Path
    if (!$file.Length) { throw "Empty input $Path" }
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

function Get-Assemblies([string] $Directory) {
    $files = @{}
    if ([IO.Directory]::Exists($Directory)) {
        foreach ($path in [IO.Directory]::EnumerateFiles($Directory, '*.dll')) {
            $name = [IO.Path]::GetFileName($path)
            $assembly = [Reflection.AssemblyName]::GetAssemblyName($path)
            if ($assembly.Name -ne [IO.Path]::GetFileNameWithoutExtension($name)) { throw "Wrong assembly in $path" }
            $files[$name] = Get-Digest $path
        }
    }
    return $files
}

function Get-Settings {
    $settings = @{
        IL2CPPInteropAssembliesPath = '{BepInEx}'
        GlobalMetadataPath = '{GameDataPath}/il2cpp_data/Metadata/global-metadata.dat'
        UnityBaseLibrariesSource = 'https://unity.bepinex.dev/libraries/{VERSION}.zip'
        ScanMethodRefs = 'true'
        UnhollowerDeobfuscationRegex = ''
    }
    $cfg = Join-Path $bep 'config/BepInEx.cfg'
    if ([IO.File]::Exists($cfg)) {
        foreach ($line in [IO.File]::ReadLines($cfg)) {
            if ($line -match '^\s*\[(.+?)\]') { $section = $Matches[1] }
            if ($section -eq 'IL2CPP' -and $line -match '^\s*(\w+)\s*=\s*(.*)$' -and $settings.ContainsKey($Matches[1])) {
                $settings[$Matches[1]] = $Matches[2].Trim()
            }
        }
    }
    return $settings
}

function Resolve-LoaderPath([string] $Value) {
    $value = $Value.Replace('{BepInEx}', $bep).Replace('{GameDataPath}', $data).Replace('{ProcessName}', $processName)
    return [IO.Path]::GetFullPath($value, $game)
}

function Get-Inputs {
    $binary = if ($env:BEPINEX_GAME_ASSEMBLY_PATH) { $env:BEPINEX_GAME_ASSEMBLY_PATH } else { 'GameAssembly.dll' }
    $binary = [IO.Path]::GetFullPath($binary, $game)
    $player = Join-Path $game 'UnityPlayer.dll'
    $unity = [Diagnostics.FileVersionInfo]::GetVersionInfo($player).ProductVersion
    if (!$unity) { throw "Unity version unavailable from $player" }
    $inputs = @{
        GameAssemblyPath = $binary
        GameAssembly = Get-Digest $binary
        MetadataPath = $metadata
        Metadata = Get-Digest $metadata
        UnityVersion = $unity.Split(' ')[0]
        UnityPlayer = Get-Digest $player
        LoaderRoot = $bep
        InteropPath = $output
    }
    # Some UnityPlayer versions end in a numeric build ID. Only trust a matching
    # release from the same null-terminated fields that BepInEx UnityInfo reads.
    $offsets = [ordered]@{ globalgamemanagers = @(0x14,0x30); 'data.unity3d' = @(0x12); mainData = @(0x14) }
    $release = $null
    foreach ($name in $offsets.Keys) {
        $path = Join-Path $data $name
        if ([IO.File]::Exists($path)) {
            $stream = [IO.File]::OpenRead($path)
            try {
                $header = [byte[]]::new(128)
                $count = $stream.Read($header, 0, $header.Length)
                foreach ($offset in $offsets[$name]) {
                    if ($count -le $offset) { continue }
                    $field = [Text.Encoding]::ASCII.GetString($header, $offset, $count - $offset)
                    if ($field -cmatch '^(\d+\.\d+\.\d+[abcfpx]\d+(?:c\d+)?)\x00') {
                        $release = $Matches[1]
                        break
                    }
                }
            } finally { $stream.Dispose() }
            if ($release) { break }
        }
    }
    if ($inputs.UnityVersion -cmatch '^(\d+\.\d+\.\d+)(?:\.\d+)?$') {
        $prefix = [regex]::Escape($Matches[1])
        if ($release -cnotmatch "^$prefix[abcfpx]") { throw "No matching Unity data version for $unity" }
        $inputs.UnityVersion = $release
    } elseif ($release -and $release -cne $inputs.UnityVersion) {
        throw "Unity player and data versions disagree: $unity and $release"
    }
    foreach ($name in 'BepInEx.Unity.IL2CPP','Il2CppInterop.Generator','Cpp2IL.Core','LibCpp2IL') {
        $path = Join-Path $bep "core/$name.dll"
        $inputs[$name] = "$([Reflection.AssemblyName]::GetAssemblyName($path).Version) $(Get-Digest $path)"
    }
    $map = Join-Path $bep 'DeobfuscationMap.csv.gz'
    if ([IO.File]::Exists($map)) { $inputs.RenameMap = Get-Digest $map }
    return $inputs + $settings
}

function Get-Changes($Old, $Current) {
    foreach ($key in $Old.Keys) {
        if ($Current[$key] -cne $Old[$key]) { $key }
    }
    foreach ($key in $Current.Keys) {
        if (!$Old.Contains($key)) { $key }
    }
}

function Read-Record($Path) {
    return [IO.File]::ReadAllText($Path) | ConvertFrom-Json -AsHashtable
}

function Get-LogText {
    if ([IO.File]::Exists($log)) { return [IO.File]::ReadAllText($log) }
    return ''
}

function Assert-Generation($Before) {
    if ($Before.Project -ne $env:UW_Project -or $Before.Log -ne $log -or !$Before.Start -or !$Before.Inputs -or
        $Before.Start -lt [DateTime]::UtcNow.AddHours(-6).Ticks -or $Before.Start -le $prior.Start) {
        throw 'Observation does not belong to this project and log'
    }
    $changed = Get-Changes $Before.Inputs $inputs
    if ($changed) { throw "Inputs changed during generation: $changed" }
    # Unity libraries can be downloaded and replaced by the generator itself.
    $text = Get-LogText
    if ($Before.Length -and $text.Length -ge $Before.Length -and (Get-TextHash $text.Substring(0,$Before.Length)) -eq $Before.Prefix) {
        $text = $text.Substring($Before.Length)
    }
    if ($text -match '(?im)^\[(Error|Fatal)\s*:\s*(InteropManager|Cpp2IL|Il2CppInteropGen)\]|Failed to (generate|preload|download Unity base libraries)') {
        throw 'Generation failed in the new log'
    }
    if ($text -notmatch '(?m)^\[\w+\s*:\s*InteropManager\]\s+Running Cpp2IL to generate dummy assemblies from (.+?)\r?$') {
        throw 'No fresh Cpp2IL generation'
    }
    if ([IO.Path]::GetFullPath($Matches[1], $game) -ne $metadata) { throw 'Generation used different metadata' }
    $version = [regex]::Escape($inputs.UnityVersion)
    $steps = @(
        'Preloader\]\s+BepInEx \d'
        "BepInEx\]\s+Running under Unity $version[ \t]*\r?$"
        'InteropManager\]\s+Running Cpp2IL '
        'InteropManager\]\s+Generating interop assemblies'
        'Il2CppInteropGen\]\s+Done!'
        'BepInEx\]\s+Chainloader initialized'
    )
    $position = -1
    foreach ($step in $steps) {
        $hits = [regex]::Matches($text, "(?m)^\[\w+\s*:\s*$step")
        if ($hits.Count -ne 1 -or $hits[0].Index -le $position) {
            throw "Missing, repeated or out-of-order generation evidence: $step"
        }
        $position = $hits[0].Index
    }
    $marker = Get-Item -LiteralPath (Join-Path $output 'assembly-hash.txt')
    if (!$marker.Length -or $marker.LastWriteTimeUtc.Ticks -le $Before.Start -or
        $marker.LastWriteTimeUtc -gt [DateTime]::UtcNow -or $marker.LastWriteTimeUtc -gt [IO.File]::GetLastWriteTimeUtc($log)) {
        throw 'No fresh marker write before chainloader startup'
    }
    foreach ($name in $outputs.Keys) {
        $file = Get-Item -LiteralPath (Join-Path $output $name)
        if ($file.LastWriteTimeUtc.Ticks -le $Before.Start -or $file.LastWriteTimeUtc -gt $marker.LastWriteTimeUtc) {
            throw "No fresh write of $name during generation"
        }
    }
}

function Get-TextHash([string] $Text) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($Text)))
}

function Stop-Check($Status, $Reason) {
    Write-Host "IL2CPP interop $Status - $Reason"
    exit 1
}

try {
    if (!$env:UW_Interop) { Stop-Check missing 'InteropPath is not configured' }
    $output = [IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetFullPath($env:UW_Interop, $PWD.Path))
    $key = Get-TextHash $output.ToUpperInvariant()
    $store = Join-Path $env:LOCALAPPDATA 'UltrawideFixes/Interop'
    $record = Join-Path $store "$key.json"
    if ($Phase -ne 'Before') {
        if (![IO.Directory]::Exists($output)) { Stop-Check missing $output }
        try { $outputs = Get-Assemblies $output } catch { Stop-Check incomplete $_ }
        foreach ($name in @('Il2Cppmscorlib.dll','UnityEngine.CoreModule.dll') + @($env:UW_Required -split '\|')) {
            if ($name -and !$outputs.ContainsKey($name)) { Stop-Check incomplete "$output lacks $name" }
        }
        if (!$outputs.ContainsKey('Assembly-CSharp.dll') -and !$env:UW_Required -and ($Phase -eq 'After' -or $outputs.Count -eq 2)) {
            Stop-Check incomplete 'No game assembly. Specify InteropExpectedAssemblies for custom game DLLs.'
        }
        if ([IO.File]::Exists($record)) {
            try { $prior = Read-Record $record } catch { $prior = $null }
            if ($prior.Schema -ne 1 -or !$prior.Start -or !$prior.Outputs.Count -or !$prior.Inputs.Count -or
                $prior.Libraries -isnot [Collections.IDictionary]) { $prior = $null }
        }
        if ($Phase -eq 'Check') {
            if (!$prior) { Write-Host "IL2CPP interop unverified - no valid generation record for $output"; exit 0 }
            foreach ($name in $prior.Outputs.Keys) {
                if (!$outputs.ContainsKey($name)) { Stop-Check incomplete "$output lacks $name" }
            }
            $changed = Get-Changes $prior.Outputs $outputs
            if ($changed) { Stop-Check stale "Changed outputs: $changed" }
        }
    }

    $game = if ($env:UW_Game) { [IO.Path]::GetFullPath($env:UW_Game, $PWD.Path) } else { Split-Path (Split-Path $output) }
    $bep = if ($env:UW_Bep) { [IO.Path]::GetFullPath($env:UW_Bep, $PWD.Path) } else { Join-Path $game 'BepInEx' }
    $log = if ($env:UW_Log) { $env:UW_Log } else { Join-Path $bep 'LogOutput.log' }
    $settings = Get-Settings
    $data = if ($env:UW_Data) { [IO.Path]::GetFullPath($env:UW_Data, $PWD.Path) } else {
        $dirs = [IO.Directory]::GetDirectories($game, '*_Data')
        if ($dirs.Count -ne 1) { throw 'Set GameDataPath for an ambiguous data directory' }
        $dirs[0]
    }
    $processName = (Split-Path $data -Leaf) -replace '_Data$',''
    $metadata = Resolve-LoaderPath $settings.GlobalMetadataPath
    $base = Resolve-LoaderPath $settings.IL2CPPInteropAssembliesPath
    if ((Join-Path $base 'interop') -ne $output) { Stop-Check stale "Configured generator path differs from $output" }
    $inputs = Get-Inputs

    if ($Phase -eq 'Before') {
        $text = Get-LogText
        $snapshot = @{
            Project = $env:UW_Project
            Inputs = $inputs
            Log = $log
            Length = $text.Length
            Prefix = Get-TextHash $text
            Start = [DateTime]::UtcNow.Ticks
        }
        $stream = [IO.File]::Open($env:UW_Observation, 'CreateNew', 'Write')
        try { $stream.Write([Text.Encoding]::UTF8.GetBytes(($snapshot | ConvertTo-Json))) } finally { $stream.Dispose() }
        Write-Host 'IL2CPP interop captured - awaiting generation'
        exit 0
    }

    $libs = Get-Assemblies (Join-Path $base 'unity-libs')
    if ($settings.UnityBaseLibrariesSource -and !$libs.Count) { Stop-Check incomplete 'Missing Unity base libraries' }
    if ($Phase -eq 'Check') {
        $changed = @(Get-Changes $prior.Inputs $inputs) + @(Get-Changes $prior.Libraries $libs)
        if ($changed) { Stop-Check stale "Changed inputs: $changed" }
        Write-Host "IL2CPP interop match - $($outputs.Count) DLLs in $output"
        exit 0
    }

    $before = Read-Record $env:UW_Observation
    Assert-Generation $before
    if ($prior -and !(Get-Changes $prior.Inputs $inputs) -and !(Get-Changes $prior.Libraries $libs)) {
        foreach ($name in $prior.Outputs.Keys) {
            if (!$outputs.ContainsKey($name)) { Stop-Check incomplete "Generation lost $name" }
        }
    }
    $proof = @{ Schema = 1; Start = $before.Start; Inputs = $inputs; Libraries = $libs; Outputs = $outputs }
    [void][IO.Directory]::CreateDirectory($store)
    $pending = Join-Path $store ([IO.Path]::GetRandomFileName())
    [IO.File]::WriteAllText($pending, ($proof | ConvertTo-Json))
    [IO.File]::Move($pending, $record, $true)
    Write-Host "IL2CPP interop recorded - $($outputs.Count) DLLs"
} catch {
    if ($Phase -ne 'Check') { Stop-Check failed $_ }
    if ($prior) { Stop-Check incomplete $_ }
    Write-Host "IL2CPP interop unverified - $_"
}
