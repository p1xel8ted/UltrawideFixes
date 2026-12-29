param([string]$ProjectDir, [string]$Libs)

function Read-Methods([string]$Path, [string]$Class) {
    $root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText($Path)).GetRoot()
    if ($root.ContainsDiagnostics) { throw "Cannot parse $Path" }
    $type = @($root.DescendantNodes() | Where-Object {
        $_ -is [Microsoft.CodeAnalysis.CSharp.Syntax.ClassDeclarationSyntax] -and $_.Identifier.ValueText -ceq $Class
    })
    if ($type.Count -ne 1) { throw "Expected one $Class in $Path" }
    $type[0].Members | Where-Object { $_ -is [Microsoft.CodeAnalysis.CSharp.Syntax.MethodDeclarationSyntax] }
}

function Get-Method($Methods, [string]$Name, [string]$Phase, [string]$Target, [switch]$BodyOnly) {
    $match = @($Methods | Where-Object { $_.Identifier.ValueText -ceq $Name })
    if ($match.Count -ne 1) { throw "Expected one $Name method" }
    $node = $match[0]
    if ($BodyOnly) { return $node.Body.ToString() }
    if ($Phase) {
        $attributes = ($node.AttributeLists.Attributes -join '') -replace '\s', ''
        if (!$attributes.Contains("Harmony$Phase") -or
            !$attributes.Contains("HarmonyPatch(typeof(UIResolutionDropdown),nameof(UIResolutionDropdown.$Target))")) {
            throw "Expected $Name to be a $Phase on UIResolutionDropdown.$Target"
        }
    }
    $node.ToString().Substring($node.Modifiers[0].SpanStart - $node.SpanStart)
}

$utils = "$Libs/game_code/OctofoxGames.Core.Runtime/OctofoxGames/Core/Utils"
$game = Read-Methods "$utils/Quality/UIResolutionDropdown.cs" UIResolutionDropdown
$save = Read-Methods "$utils/PlayerSaveHelper.cs" PlayerSaveHelper
$fix = Read-Methods "$ProjectDir/Patches.cs" Patches
@"
$(Get-Content -LiteralPath "$PSScriptRoot/WildWoods.cs" -Raw)
static partial class PlayerSaveHelper
{
    $(Get-Method $save TryGetInt)
}
partial class UIResolutionDropdown
{
    public void Initialize()
    {
        $(Get-Method $game Initialize -BodyOnly)
        Patches.RestoreResolution(this);
    }
    $(Get-Method $game OnDestroy)
    $(Get-Method $game IsResolutionEqual)
    public void OnResolutionValueChanged(int index)
    {
        $(Get-Method $game OnResolutionValueChanged -BodyOnly)
        Patches.RememberResolution(this, index);
    }
    $(Get-Method $game OnFullscreenModeValueChanged)
    public void SetScreenValue()
    {
        if (!Patches.HasResolution(this)) return;
        $(Get-Method $game SetScreenValue -BodyOnly)
    }
    public void InitializeOptions()
    {
        $(Get-Method $game InitializeOptions -BodyOnly)
        Patches.UIResolutionDropdown_InitializeOptions(this);
    }
}
static class Patches
{
    private static void LogChange(string key, string text) { }
    $(Get-Method $fix UIResolutionDropdown_InitializeOptions Postfix InitializeOptions)
    $(Get-Method $fix RestoreResolution Postfix Initialize)
    $(Get-Method $fix RememberResolution Postfix OnResolutionValueChanged)
    $(Get-Method $fix HasResolution Prefix SetScreenValue)
}
"@
