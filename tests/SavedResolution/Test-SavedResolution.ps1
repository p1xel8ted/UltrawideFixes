#requires -Version 7.5
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $ProjectDir,
    [string] $ProjectFile,
    [switch] $Prepare,
    [string] $Libs,
    [string] $Sources,
    [string] $Fixture,
    [switch] $SelfTest
)
$ErrorActionPreference = 'Stop'
$ProjectDir = (Get-Item -LiteralPath $ProjectDir).FullName
if (!$Libs) { $Libs = Join-Path $ProjectDir '../libs' }
if ($SelfTest) {
    Add-Type -TypeDefinition (Get-Content -LiteralPath "$PSScriptRoot/Scenarios.cs" -Raw)
    [Scenarios]::SelfTest()
    return
}

if (!$ProjectFile) {
    $projects = @(Get-ChildItem -LiteralPath $ProjectDir -File -Filter '*.csproj')
    if ($projects.Count -eq 1) { $ProjectFile = $projects[0].FullName }
}
$name = Split-Path $ProjectDir -Leaf
if ($ProjectFile) {
    $name = [IO.Path]::GetFileNameWithoutExtension($ProjectFile)
    if (!$Fixture -and !$Sources) {
        $xml = [xml][IO.File]::ReadAllText($ProjectFile)
        $Fixture = $xml.Project.PropertyGroup.SavedResolutionTest | Where-Object { $_ } | Select-Object -First 1
    }
}

# The registration is generated, never written into the csproj during a build.
# Rediscover on incremental builds too. A refresh can change only the game code.
$plan = Join-Path $ProjectDir "obj/$name.saved-resolution.json"
function Save-Registration([string] $State) {
    $record = [ordered]@{
        project = $name
        test = $Fixture
        state = $State
        inputs = @($inputs | ForEach-Object { [IO.Path]::GetRelativePath($ProjectDir, $_) })
    }
    $null = [IO.Directory]::CreateDirectory((Split-Path $plan))
    $temp = "$plan.$([guid]::NewGuid()).tmp"
    [IO.File]::WriteAllText($temp, ($record | ConvertTo-Json))
    [IO.File]::Move($temp, $plan, $true)
}

$inputs = @()
$folder = Split-Path $ProjectDir -Leaf
if (!$Fixture -and $folder -cmatch '^[A-Za-z_][A-Za-z0-9_]*$' -and $folder -ne 'AutoMenu' -and
    (Test-Path -LiteralPath "$PSScriptRoot/$folder.ps1")) {
    $Fixture = $folder
}
if (!$Fixture) {
    $inputs = @(& "$PSScriptRoot/Find-SavedMenu.ps1" -ProjectDir $ProjectDir -Libs $Libs -Sources $Sources)
    if (!$inputs.Count) {
        if (Test-Path -LiteralPath $plan) {
            $last = Get-Content -LiteralPath $plan -Raw | ConvertFrom-Json
            if ($last.test) {
                $Fixture = $last.test
                $inputs = @($last.inputs | ForEach-Object { [IO.Path]::GetFullPath($_, $ProjectDir) })
                Save-Registration 'missing-inputs'
                $message = "UW001 $name lost its registered saved resolution test. Check the refresh and save path before removing the obsolete registration at $plan."
                if ($Prepare) { Write-Host $message; return }
                throw $message
            }
        }
        return
    }
    $Fixture = 'AutoMenu'
    $adapter = & "$PSScriptRoot/AutoMenu.ps1" -Files $inputs -ProjectDir $ProjectDir -Sources $Sources
    if (!$adapter) {
        Save-Registration 'needs-adapter'
        $message = "UW001 $name saves a menu position in $($inputs -join ', '). Add the game callbacks to tests/SavedResolution before deployment. See $plan and tests/SavedResolution/README.md."
        if ($Prepare) { Write-Host $message; return }
        throw $message
    }
} else {
    if ($Fixture -cnotmatch '^[A-Za-z_][A-Za-z0-9_]*$' -or $Fixture -eq 'AutoMenu') {
        throw "Invalid saved resolution adapter '$Fixture'"
    }
    if (!(Test-Path -LiteralPath "$PSScriptRoot/$Fixture.ps1")) { throw "Missing saved resolution test $Fixture" }
}
Save-Registration 'registered'
if ($Prepare) {
    Write-Host "Registered saved resolution test $Fixture for $name"
    return
}

try {
    if ($Fixture -ne 'AutoMenu') {
        $adapter = & "$PSScriptRoot/$Fixture.ps1" -ProjectDir $ProjectDir -Libs $Libs
    }
    $common = Get-Content -LiteralPath "$PSScriptRoot/Scenarios.cs" -Raw
    Add-Type -TypeDefinition ($common + [Environment]::NewLine + $adapter)
    [Scenarios]::SelfTest()
    Write-Output "Testing saved resolutions for $Fixture ($name)"
    $test = New-Object -TypeName $Fixture
    $test.Run()
    Save-Registration 'passed'
} catch {
    Save-Registration 'failed'
    throw
}
