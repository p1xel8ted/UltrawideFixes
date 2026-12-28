# Starts a new fix from _Template.
#
#   .\new-fix.ps1 -Name NineSols -Title 'Nine Sols' -GamePath 'G:\SteamLibrary\steamapps\common\Nine Sols'
#
# -Name is the folder, project and namespace name (letters and digits only).
# -Title is the game's name as it should read in the plugin name.
# The Mono or IL2CPP template is picked by looking for GameAssembly.dll in the game folder.

param(
    [Parameter(Mandatory)][string]$Name,
    [Parameter(Mandatory,ParameterSetName='Unity')][string]$Title,
    [Parameter(Mandatory,ParameterSetName='Unity')][string]$GamePath,
    [Parameter(Mandatory,ParameterSetName='Native')][ValidateSet('x86','x64')][string]$Native
)

$ErrorActionPreference = 'Stop'

if ($Name -notmatch '^[A-Za-z][A-Za-z0-9]*$') { throw "-Name must be letters and digits only, starting with a letter." }
$dest = Join-Path $PSScriptRoot $Name
if (Test-Path -LiteralPath $dest) { throw "$dest already exists." }

if ($Native) {
    New-Item -ItemType Directory -Path $dest | Out-Null
    foreach ($file in Get-ChildItem "$PSScriptRoot\_Template\Native" -File) {
        $text = [IO.File]::ReadAllText($file.FullName).Replace('__Name__', $Name).Replace('__Arch__', $Native)
        [IO.File]::WriteAllText((Join-Path $dest $file.Name), $text)
    }
    Write-Host "Created $Native starter in $dest. Verify game targets before deployment."
    return
}

$GamePath = $GamePath.TrimEnd('\', '/')
if (-not (Test-Path -LiteralPath $GamePath -PathType Container)) { throw "Game folder not found at $GamePath" }
$il2cpp = Test-Path -LiteralPath (Join-Path $GamePath 'GameAssembly.dll')
$kind = if ($il2cpp) { 'IL2CPP' } else { 'Mono' }
$template = Join-Path $PSScriptRoot "_Template\$kind"

$dataDir = @(Get-ChildItem -LiteralPath $GamePath -Directory -Filter '*_Data')
if ($dataDir.Count -ne 1) { throw "Expected one *_Data folder in $GamePath, found $($dataDir.Count)." }

Copy-Item -LiteralPath $template -Destination $dest -Recurse
Rename-Item -LiteralPath (Join-Path $dest '__Name__') -NewName $Name
$project = Join-Path $dest $Name
Rename-Item -LiteralPath (Join-Path $project '__Name__.csproj') -NewName "$Name.csproj"

foreach ($file in Get-ChildItem -LiteralPath $project -File) {
    $text = [IO.File]::ReadAllText($file.FullName)
    # The project file names the DLL after the title, so keep characters like & out of it.
    $title = if ($file.Extension -eq '.csproj') { $Title.Replace('&', 'and') } else { $Title }
    $text = $text.Replace('__Name__', $Name).Replace('__Title__', $title).Replace('__guid__', $Name.ToLowerInvariant())
    [IO.File]::WriteAllText($file.FullName, $text)
}

$folderName = Split-Path $GamePath -Leaf
if ($il2cpp) {
    $paths = @"
        <!-- Path to your BepInEx plugins folder -->
        <BepInExPluginsPath>`$(GamePath)\BepInEx\plugins</BepInExPluginsPath>

        <!-- Path to the interop assemblies BepInEx generates on first run -->
        <InteropPath>`$(GamePath)\BepInEx\interop</InteropPath>
"@
} else {
    $paths = @"
        <!-- Path to your game's managed folder -->
        <ManagedPath>`$(GamePath)\$($dataDir[0].Name)\Managed</ManagedPath>

        <!-- Path to your BepInEx plugins folder -->
        <BepInExPluginsPath>`$(GamePath)\BepInEx\plugins</BepInExPluginsPath>

        <!-- Path to your stripped libs folder -->
        <StrippedLibs>`$(MSBuildProjectDirectory)\..\libs</StrippedLibs>
"@
}
$envProps = @"
<Project>
    <PropertyGroup>
        <!-- Name of your game folder -->
        <GameFolderName>$folderName</GameFolderName>

        <!-- Path to your game installation -->
        <GamePath>$GamePath</GamePath>

$paths

        <ConfigManagerPath>..\..\ConfigManager</ConfigManagerPath>
    </PropertyGroup>
</Project>
"@
[IO.File]::WriteAllText((Join-Path $project 'Environment.props'), $envProps)

Push-Location $dest
try {
    dotnet new sln --name $Name --format sln | Out-Null
    dotnet sln "$Name.sln" add "$Name\$Name.csproj" | Out-Null
} finally {
    Pop-Location
}

Write-Host "Created $kind fix in $dest" -ForegroundColor Green
if ($il2cpp) {
    Write-Host "Install BepInEx 6 and run the game once so BepInEx\interop exists, then build."
} else {
    Write-Host "Next: cd $Name; ..\update-game-code.ps1   (fills libs\ and decompiles the game)"
}
