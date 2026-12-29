param([string]$ProjectDir, [string]$Libs)

# Keep the real method bodies, including sorting, label construction and Save calls.
function Read-Members([string]$Path, [string]$ClassName) {
    $source = [IO.File]::ReadAllText($Path)
    $root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot()
    if ($root.ContainsDiagnostics) { throw "Cannot parse $Path" }
    $type = @($root.DescendantNodes() | Where-Object {
        $_ -is [Microsoft.CodeAnalysis.CSharp.Syntax.ClassDeclarationSyntax] -and $_.Identifier.ValueText -ceq $ClassName
    })
    if ($type.Count -ne 1) { throw "Expected one $ClassName in $Path" }
    $type[0].Members
}

function Get-Callback($Members, [string]$Name, [string]$Phase, [string]$Target, [switch]$BodyOnly) {
    $match = @($Members | Where-Object { $_.Identifier.ValueText -ceq $Name })
    if ($match.Count -ne 1) { throw "Expected one $Name callback" }
    if ($BodyOnly) { return $match[0].Body.ToString() }
    $node = $match[0]
    if ($Phase) {
        $attributes = ($node.AttributeLists.Attributes -join '') -replace '\s', ''
        if (!$attributes.Contains("Harmony$Phase") -or
            !$attributes.Contains("HarmonyPatch(typeof(S_UI_SettingsManager),nameof(S_UI_SettingsManager.$Target))")) {
            throw "Expected $Name to be a $Phase on S_UI_SettingsManager.$Target"
        }
    }
    $node.ToString().Substring($node.Modifiers[0].SpanStart - $node.SpanStart)
}

$game = Read-Members "$Libs/game_code/Assembly-CSharp/S_UI_SettingsManager.cs" S_UI_SettingsManager
$fix = Read-Members "$ProjectDir/Patches.cs" Patches
$fixture = Get-Content -LiteralPath "$PSScriptRoot/Kodama.cs" -Raw
@"
$fixture
partial class S_UI_SettingsManager
{
    $(Get-Callback $game InitiateResolution)
    $(Get-Callback $game LoadSavedSettings)
    public void SetResolution(int index)
    {
        Kodama.BeforeSet(this, index);
        $(Get-Callback $game SetResolution -BodyOnly)
        Kodama.AfterSet(this, index);
    }
}
public partial class Kodama
{
    $(Get-Callback $fix BeforeList Prefix InitiateResolution)
    $(Get-Callback $fix AddSizes Postfix InitiateResolution)
    $(Get-Callback $fix Monitor)
    $(Get-Callback $fix FirstRun Prefix LoadSavedSettings)
    $(Get-Callback $fix RestoreSize)
    $(Get-Callback $fix RememberSize Prefix SetResolution)
    $(Get-Callback $fix Selected Postfix SetResolution)
    internal static void BeforeSet(S_UI_SettingsManager menu, int index) => RememberSize(menu, index);
    internal static void AfterSet(S_UI_SettingsManager menu, int index) => Selected(menu, index);
}
"@
