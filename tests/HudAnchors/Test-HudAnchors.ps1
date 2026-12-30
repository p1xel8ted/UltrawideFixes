#requires -Version 7.5
# Run in a fresh pwsh -NoProfile -File process. No game assemblies or project builds.
# Default checks production strictly. -SelfTest checks the detector with known good
# and deliberately bad samples, then runs production with stale writes as warnings.
[CmdletBinding()]
param(
    [ValidateSet('All', 'Both', 'Haste', 'Voidwrought', 'Kaze')]
    [string] $Owner = 'All',
    [switch] $SelfTest
)
$ErrorActionPreference = 'Stop'

# Use PowerShell's bundled Roslyn with DEBUG undefined. Keep member bodies verbatim,
# excluding Harmony attributes and unrelated patches that would require game DLLs.
function Read-Members($Path, [string[]] $Names, $Subscription) {
    $source = Get-Content -LiteralPath "$PSScriptRoot/../../src/$Path" -Raw
    $root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot()
    if ($root.ContainsDiagnostics) { throw "Cannot parse $Path" }
    $members = $root.Members[0].Members[0].Members
    foreach ($name in $Names) {
        $match = @($members | Where-Object {
            $_.Identifier.ValueText -ceq $name -or $_.Declaration.Variables.Identifier.ValueText -ccontains $name
        })
        if ($match.Count -ne 1) { throw "Expected one $name in $Path" }
        $member = $match[0]
        $start = $member.Modifiers[0].SpanStart
        $source.Substring($start, $member.Span.End - $start)
    }
    if ($Subscription) {
        $statements = ($members | Where-Object { $_.Identifier.ValueText -ceq $Subscription.Method }).Body.Statements
        $subscriptionStatement = @($statements | Where-Object { [string]$_.Expression.Left -ceq $Subscription.Event })
        if ($subscriptionStatement.Count -ne 1) { throw "Missing or ambiguous setting callback in $Path" }
        "public static void Subscribe() { $($subscriptionStatement[0]) }"
    }
}

# "Both" keeps the original Haste and Voidwrought pair for existing callers.
$kazeResult = 0
if ($Owner -in 'All', 'Kaze') {
    $canvas = Get-Content -LiteralPath "$PSScriptRoot/../../src/KazeWildMasks/KazeWildMasks/CanvasFit.cs" -Raw
    $kaze = Get-Content -LiteralPath "$PSScriptRoot/KazeFixture.cs" -Raw
    Add-Type -TypeDefinition @"
$kaze
public static class Plugin {
    public static Setting UiAspect = new();
    public static Setting HudAspect = new();
    public static Log Logger = new();
    $(Read-Members KazeWildMasks/KazeWildMasks/Plugin.cs @() @{Method='Load'; Event='HudAspect.SettingChanged'})
    $((Read-Members KazeWildMasks/KazeWildMasks/Plugin.cs @() @{Method='Load'; Event='UiAspect.SettingChanged'}).Replace('void Subscribe()', 'void SubscribeMenu()'))
}
public static class Patches {
    $(Read-Members KazeWildMasks/KazeWildMasks/Patches.cs Native,HudAspect,MenuAspect,AspectOf,UiAspectChanged)
}
$($canvas.Replace('namespace KazeWildMasks;', ''))
"@
    $kazeResult = [KazeWildMasks.KazeFixture]::Run($SelfTest.IsPresent)
    if ($Owner -eq 'Kaze') { exit $kazeResult }
}

$fixture = Get-Content -LiteralPath "$PSScriptRoot/Fixture.cs" -Raw
$layout = Get-Content -LiteralPath "$PSScriptRoot/../../src/Haste/Haste/HudLayout.cs" -Raw
$production = @"
namespace Haste {
    public static class Plugin {
        public static ConfigEntry<string> HUDAspect = new();
        $(Read-Members Haste/Haste/Plugin.cs CurrentAspect @{Method='SetupDisplayConfigurations'; Event='HUDAspect.SettingChanged'})
    }
    public static class Utils {
        $(Read-Members Haste/Haste/Utils.cs GetPreferredAspect,AspectOf)
    }
    public static class Patches {
        $(Read-Members Haste/Haste/Patches.cs GameplayUIManager_Start)
    }
}
namespace Voidwrought {
    public static class Plugin {
        public static ConfigEntry<bool> ExpandMenus = new(), ExpandHUD = new();
        $(Read-Members Voidwrought/Voidwrought/Plugin.cs MainWidth,MainHeight @{Method='Awake'; Event='ExpandMenus.SettingChanged'})
    }
    public static class Patches {
        $(Read-Members Voidwrought/Voidwrought/Patches.cs ScreenFade,CinematicBlinds,MenuCanvases,HudCanvas,OriginalAnchors,IsMenuPart,UpdateLayout,Squeeze,AddMenuCanvas,Menu_Start,Menu_Open)
    }
}
"@
Add-Type -TypeDefinition "$fixture`n$production`nnamespace Haste { $($layout.Replace('namespace Haste;', '')) }"
$pairResult = [Fixture]::Run($Owner.ToLowerInvariant(), $SelfTest.IsPresent)
exit ($kazeResult -bor $pairResult)
