#requires -Version 7.5
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $ProjectDir,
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

if (!$Fixture) {
    $name = Split-Path $ProjectDir -Leaf
    if (Test-Path -LiteralPath "$PSScriptRoot/$name.ps1") {
        $Fixture = $name
    } else {
        # An index may refer to a disabled menu or a fixed preset. Flag it for source review.
        $files = if ($Sources) {
            Get-Content -LiteralPath $Sources
        } else {
            Get-ChildItem -LiteralPath $ProjectDir -File -Filter '*.cs' -Recurse |
                Where-Object FullName -NotMatch '[/\\](obj|bin|libs|game_code)[/\\]' | ForEach-Object FullName
        }
        $source = ($files | ForEach-Object { [IO.File]::ReadAllText($_) }) -join [Environment]::NewLine
        $list = '\b\w*resolution(?:Dropdown|s|Texts)\b|\bList<Resolution>'
        $saved = 'PlayerPrefs\.(?:Get|Set)Int\s*\(\s*(?:"[^"]*resolution[ _]?(?:index|idx)[^"]*"|\w*resolution(?:Index|Idx)\w*)|PlayerPrefs\.SetInt\s*\([^,]*,\s*[\w.]*resolutionDropdown\.value|(?:saveData|SaveSettings)(?:\.\w+)*\.\w*resolutionIndex\b'
        if ($source -match $list -and $source -match $saved) {
            Write-Output "SavedResolution : warning UW001: $name may save a resolution index. Inspect save and restore, then register a SavedResolutionTest for an editable list. No strict test ran."
        }
        return
    }
}
if ($Fixture -cnotmatch '^[A-Za-z_][A-Za-z0-9_]*$') { throw "Invalid saved resolution fixture name '$Fixture'" }
$common = Get-Content -LiteralPath "$PSScriptRoot/Scenarios.cs" -Raw
$adapter = & "$PSScriptRoot/$Fixture.ps1" -ProjectDir $ProjectDir -Libs $Libs
Add-Type -TypeDefinition ($common + [Environment]::NewLine + $adapter)
[Scenarios]::SelfTest()
Write-Output "Testing saved resolutions for $Fixture"
$test = New-Object -TypeName $Fixture
$test.Run()
