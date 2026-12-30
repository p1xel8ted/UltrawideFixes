#requires -Version 7.5
# Run in a fresh PowerShell process. Compile the title, map and resize callbacks without the game DLLs.
[CmdletBinding()]
param([switch]$SelfTest)
$ErrorActionPreference = 'Stop'
$source = Get-Content -LiteralPath "$PSScriptRoot/../../src/KazeWildMasks/KazeWildMasks/Patches.cs" -Raw
$syntax = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot()
if ($syntax.ContainsDiagnostics) { throw 'Cannot parse the Kaze patches.' }
$members = $syntax.Members[0].Members[0].Members
$names = @(
    'Native', 'CloudsAspect', 'Aspect', '_menu', 'MenuLayers', '_width',
    '_confirmFrame', '_mapSky', '_skyWidth', 'MonitorWidth', 'MonitorHeight',
    '_arrival', 'Flashes', 'FitFlashes', 'CheckFlash', 'FitLayer',
    'MenuScene_SceneStart', 'CheckDisplay', 'MapCameras', 'FitMap', 'FitMenu', '_storyCamera',
    'CheckStoryCamera', 'EndStoryCamera', 'AspectRatioUtility_CalculateRectCamera'
)
$callbacks = foreach ($name in $names) {
    $found = @($members | Where-Object {
        $_.Identifier.ValueText -ceq $name -or $_.Declaration.Variables.Identifier.ValueText -ccontains $name
    })
    if ($found.Count -ne 1) { throw "Expected one Kaze patch member named $name." }
    # Omit Harmony attributes. Keep the complete declaration, including paired width and height fields.
    $start = $found[0].Modifiers[0].SpanStart
    $source.Substring($start, $found[0].Span.End - $start)
}
$fixture = Get-Content -LiteralPath "$PSScriptRoot/KazeMenuFixture.cs" -Raw
Add-Type -TypeDefinition @"
$fixture
public static class Patches
{
    $($callbacks -join [Environment]::NewLine)
}
"@
[KazeWildMasks.KazeMenuFixture]::Run($SelfTest.IsPresent)
