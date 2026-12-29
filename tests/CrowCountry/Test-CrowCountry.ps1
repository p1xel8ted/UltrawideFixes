#requires -Version 7.5
# Run in a fresh pwsh process. No game, Unity installation or NuGet restore needed.
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot '../../src/CrowCountry/CrowCountry'

# Compile the fix's own callbacks without the Harmony attributes or unrelated patches.
function Read-CrowClass([string] $File) {
    $text = Get-Content -LiteralPath (Join-Path $source $File) -Raw
    $root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($text).GetRoot()
    $classes = @($root.Members[0].Members)
    if ($root.ContainsDiagnostics -or $classes.Count -ne 1) { throw "Cannot read $File" }
    return $classes[0]
}

function Read-CrowMembers([string] $File, [string[]] $Names) {
    $class = Read-CrowClass $File
    foreach ($name in $Names) {
        $selected = @($class.Members | Where-Object { $_.Identifier.ValueText -ceq $name })
        if ($selected.Count -ne 1) { throw "Expected one $name in $File" }
        $member = $selected[0]
        $member.ToString().Substring($member.Modifiers[0].SpanStart - $member.SpanStart)
    }
}

$fixture = Get-Content -LiteralPath "$PSScriptRoot/Fixture.cs" -Raw
$adjuster = Read-CrowClass 'MonoBehaviours/FovAdjuster.cs'
Add-Type -TypeDefinition @"
$fixture
$(Read-CrowClass 'Const.cs')
$(Read-CrowClass 'Instances.cs')
$(Read-CrowClass 'Generics/WriteOnce.cs')
public partial class FovAdjuster : Component {
    $($adjuster.Members)
}
static class Extensions {
    $(Read-CrowMembers 'Misc/Extensions.cs' TryAddComponent)
}
static class Patches {
    $(Read-CrowMembers 'Patches/Patches.cs' PlayMakerFSM_OnEnable,FovAdjusterEnabled)
}
static class Plugin {
    internal static readonly Setting FieldOfView = new(25);
    $(Read-CrowMembers 'Plugin.cs' OriginalCameraFov,IntroSkipScenes,EndingSkipScenes,UpdateCamera,GetDefaultCameraFov)
}
"@
[CrowCountry.Fixture]::Run()
