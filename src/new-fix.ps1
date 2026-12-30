# Starts a new fix from _Template.
#
#   .\new-fix.ps1 -Name NineSols -Title 'Nine Sols' -GamePath 'G:\SteamLibrary\steamapps\common\Nine Sols'
#
# -Name is the folder, project and namespace name (letters and digits only).
# -Title is the game's name as it should read in the plugin name.
# Pass the game executable when the folder contains multiple Unity players.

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
        [IO.File]::WriteAllText((Join-Path $dest $file.Name.Replace('__Name__', $Name)), $text)
    }
    Write-Host "Created $Native starter in $dest. Verify game targets before deployment."
    return
}

$unity = & "$PSScriptRoot\Invoke-UnityChecks.ps1" -GamePath $GamePath
$dataDir = @($unity.DataDir)
$GamePath = $unity.DataDir.Parent.FullName
$il2cpp = $unity.Il2Cpp
$kind = if ($il2cpp) { 'IL2CPP' } else { 'Mono' }
$template = Join-Path $PSScriptRoot "_Template\$kind"

Copy-Item -LiteralPath $template -Destination $dest -Recurse
Rename-Item -LiteralPath (Join-Path $dest '__Name__') -NewName $Name
$project = Join-Path $dest $Name
Rename-Item -LiteralPath (Join-Path $project '__Name__.csproj') -NewName "$Name.csproj"

foreach ($file in Get-ChildItem -LiteralPath $project -File) {
    $text = [IO.File]::ReadAllText($file.FullName)
    # The project file names the DLL after the title, so keep characters like & out of it.
    $fileTitle = if ($file.Extension -eq '.csproj') { $Title.Replace('&', 'and') } else { $Title }
    $text = $text.Replace('__Name__', $Name).Replace('__Title__', $fileTitle).Replace('__guid__', $Name.ToLowerInvariant())
    [IO.File]::WriteAllText($file.FullName, $text)
}

if ($il2cpp) {
    $paths = @"
        <!-- Path to your BepInEx plugins folder -->
        <BepInExPluginsPath>`$(GamePath)\BepInEx\plugins</BepInExPluginsPath>

        <!-- Path to the interop assemblies BepInEx generates on first run -->
        <InteropPath>`$(GamePath)\BepInEx\interop</InteropPath>
        <GameDataPath />
"@
} else {
    $paths = @"
        <!-- Path to your game's managed folder -->
        <ManagedPath />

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
        <GameFolderName />

        <!-- Path to your game installation -->
        <GamePath />

        <UnityPlayer />
$paths

        <ConfigManagerPath>..\..\ConfigManager</ConfigManagerPath>
    </PropertyGroup>
</Project>
"@
# Let the XML writer escape installation names without changing the paths MSBuild reads.
$xml = [System.Xml.XmlDocument]::new()
$xml.PreserveWhitespace = $true
$xml.LoadXml($envProps)
$group = $xml.Project.PropertyGroup
$group.GameFolderName = Split-Path $GamePath -Leaf
$group.GamePath = $GamePath
$group.UnityPlayer = [string]$unity.Player
if ($il2cpp) {
    $group.GameDataPath = '$(GamePath)\' + $dataDir[0].Name
} else {
    $group.ManagedPath = '$(GamePath)\' + $dataDir[0].Name + '\Managed'
}
$xml.Save((Join-Path $project 'Environment.props'))

function Invoke-StarterDotnet {
    $output = dotnet @args
    if ($LASTEXITCODE -ne 0) {
        throw "dotnet $args failed (exit $LASTEXITCODE). $output"
    }
    return $output
}

Push-Location -LiteralPath $dest
try {
    $relativeProject = Join-Path $Name "$Name.csproj"
    try {
        $xml.Load((Join-Path $project "$Name.csproj"))
    } catch {
        throw "Invalid project XML in $relativeProject. $_"
    }
    Invoke-StarterDotnet new sln --name $Name --format sln | Out-Null
    Invoke-StarterDotnet sln "$Name.sln" add $relativeProject | Out-Null
    $projects = Invoke-StarterDotnet sln "$Name.sln" list
    if ($projects -notcontains $relativeProject) {
        throw "$relativeProject is missing from $Name.sln."
    }
} catch {
    throw "Incomplete starter in $dest. $_"
} finally {
    Pop-Location
}

$menuChecks = Join-Path $PSScriptRoot '../tests/SavedResolution/Test-SavedResolution.ps1'
if (Test-Path -LiteralPath $menuChecks) {
    & $menuChecks -ProjectDir $project -ProjectFile "$project/$Name.csproj" -Prepare
}
Write-Host "Created $kind fix in $dest" -ForegroundColor Green
if ($il2cpp) {
    Write-Host "Use the IL2CPP setup workflow in src\Interop to record generation before building."
} else {
    Write-Host "Next: cd $Name; ..\update-game-code.ps1   (fills libs\ and decompiles the game)"
}
