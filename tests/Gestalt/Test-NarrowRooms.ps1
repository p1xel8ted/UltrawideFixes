#requires -Version 7.5
# Run in a fresh pwsh process. No installed game, game assemblies or project build required.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'

# As in HudAnchors, keep the real production bodies. Harmony attributes need the game's DLLs.
function Read-GestaltMembers([string]$File, [string[]]$Names) {
    $source = Get-Content -Raw -LiteralPath "$PSScriptRoot/../../src/GestaltSteamCinder/GestaltSteamCinder/$File"
    $root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot()
    if ($root.ContainsDiagnostics) { throw "Cannot parse $File" }
    $members = $root.Members[0].Members[0].Members
    foreach ($name in $Names) {
        $match = @($members | Where-Object {
            $_.Identifier.ValueText -ceq $name -or $_.Declaration.Variables.Identifier.ValueText -ccontains $name
        })
        if ($match.Count -ne 1) { throw "Expected one $name in $File" }
        $member = $match[0]
        $start = $member.Modifiers[0].SpanStart
        $source.Substring($start, $member.Span.End - $start)
    }
    if ($File -eq 'Plugin.cs') {
        $load = ($members | Where-Object { $_.Identifier.ValueText -ceq 'Load' }).Body
        $binding = @($load.Statements | Where-Object { [string]$_.Expression.Left -ceq 'NarrowRooms.SettingChanged' })
        if ($binding.Count -ne 1) { throw 'Expected one Narrow Rooms callback in Load' }
        "public static void Subscribe() { $($binding[0]) }"
    }
}

$fixture = Get-Content -Raw -LiteralPath "$PSScriptRoot/Fixture.cs"
$plugin = Read-GestaltMembers 'Plugin.cs' @('NarrowRoomsBlackBars', 'NarrowRoomsZoomIn', 'NarrowRoomsShowOutside')
$patches = Read-GestaltMembers 'Patches.cs' @(
    'NativeAspect', 'IsWide', '_widened', '_cameraHandler', 'CameraHandleNonPixelResolutions_SetCamera',
    'ProCamera2DNumericBoundaries_OverrideSize_Prefix', 'ProCamera2DNumericBoundaries_OverrideSize_Postfix',
    'ProCamera2DNumericBoundaries_AdjustDelta_Prefix', 'ProCamera2DNumericBoundaries_AdjustDelta_Postfix',
    'WidenLimits', 'RestoreLimits', 'ResetRoomZoom', 'BoxPictureTo'
)
Add-Type -TypeDefinition @"
$fixture
static partial class Plugin { $($plugin -join [Environment]::NewLine) }
static partial class Patches { $($patches -join [Environment]::NewLine) }
"@
[GestaltFixture]::Run()
python -I -B "$PSScriptRoot/test_compare.py"
if ($LASTEXITCODE -ne 0) { throw 'Gestalt capture comparator tests failed' }
Write-Output 'Gestalt offline checks passed. In-game framing and movement require separate captures.'
