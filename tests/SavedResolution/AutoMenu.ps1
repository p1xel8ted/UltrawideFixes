# Turn a single standard Unity menu into a fixture. Never load a game assembly,
# copy field initializers, or run arbitrary class members or lifecycle callbacks.
param([string[]] $Files, [string] $ProjectDir, [string] $Sources)
$ErrorActionPreference = 'Stop'

function Test-MenuBody($Body, $List, $Drop, $SaveCall) {
    if (!$Body -or $Body.ContainsDirectives) { return $false }
    $kinds = @(
        'Block','LocalDeclarationStatement','VariableDeclaration','VariableDeclarator','EqualsValueClause',
        'IdentifierName','PredefinedType','ThisExpression','ExpressionStatement','ReturnStatement',
        'IfStatement','ElseClause','SimpleAssignmentExpression','SimpleMemberAccessExpression',
        'InvocationExpression','ArgumentList','Argument','ElementAccessExpression','BracketedArgumentList',
        'NumericLiteralExpression','StringLiteralExpression','TrueLiteralExpression','FalseLiteralExpression',
        'ParenthesizedExpression','SimpleLambdaExpression','Parameter','ConditionalExpression',
        'LogicalOrExpression','LogicalAndExpression','LogicalNotExpression','EqualsExpression','NotEqualsExpression',
        'LessThanExpression','GreaterThanExpression','LessThanOrEqualExpression','GreaterThanOrEqualExpression',
        'SubtractExpression','UnaryMinusExpression','CastExpression'
    )
    $calls = @('PlayerPrefs.GetInt','PlayerPrefs.SetInt','PlayerPrefs.Save','Screen.SetResolution',
        'Mathf.Clamp','Math.Clamp','Array.FindIndex',"$List.FindIndex","$Drop.SetValueWithoutNotify",
        "$Drop.RefreshShownValue")
    if ($SaveCall) { $calls += $SaveCall }
    foreach ($node in $Body.DescendantNodes()) {
        $kind = $node.Kind().ToString()
        if ($kind -cnotin $kinds) { return $false }
        if ($kind -eq 'InvocationExpression') {
            $target = $node.Expression.ToString() -creplace '^this\.',''
            if ($target -cnotin $calls) { return $false }
        }
        if ($kind -eq 'SimpleMemberAccessExpression' -and $node.Parent.Kind().ToString() -ne 'InvocationExpression' -and
            $node.Name.Identifier.Text -cnotin @('width','height','value','Count','Length','fullScreen','fullScreenMode',
                'Windowed','FullScreenWindow',$List,$Drop)) {
            return $false
        }
    }
    return $true
}

function Get-MenuAdapter($Type) {
    $fields = @($Type.Members | Where-Object { $_.Kind().ToString() -eq 'FieldDeclaration' })
    $sizes = @($fields | Where-Object { $_.Declaration.Type.ToString() -cmatch '^(List<Resolution>|Resolution\[\])$' })
    $drops = @($fields | Where-Object { $_.Declaration.Type.ToString() -cmatch '^(TMP_)?Dropdown$' })
    if ($sizes.Count -ne 1 -or $drops.Count -ne 1 -or
        $sizes[0].Declaration.Variables.Count -ne 1 -or $drops[0].Declaration.Variables.Count -ne 1) { return }
    $listType = $sizes[0].Declaration.Type.ToString()
    $convert = if ($listType -eq 'Resolution[]') { 'ToArray' } else { 'ToList' }
    $list = $sizes[0].Declaration.Variables[0].Identifier.Text
    $drop = $drops[0].Declaration.Variables[0].Identifier.Text
    $methods = @($Type.Members | Where-Object {
        $_.Kind().ToString() -eq 'MethodDeclaration' -and $_.ReturnType.ToString() -ceq 'void' -and $_.Body
    })
    $writes = @($methods | Where-Object { $_.Body.ToString() -cmatch 'PlayerPrefs\.SetInt\s*\(' })
    $reads = @($methods | Where-Object { $_.Body.ToString() -cmatch 'PlayerPrefs\.GetInt\s*\(' })
    if ($writes.Count -ne 1 -or $reads.Count -ne 1 -or $reads[0].ParameterList.Parameters.Count) { return }
    $write = $writes[0]
    $read = $reads[0]
    # A separate owner can replace the selection or labels after the two callbacks.
    # A fixture that never calls that code cannot establish the menu result.
    foreach ($member in $Type.Members) {
        if ($member -eq $read -or $member -eq $write -or $member.Kind().ToString() -eq 'FieldDeclaration') { continue }
        $tokens = $member.DescendantTokens().Text
        if ($tokens -ccontains $list -or $tokens -ccontains $drop -or $tokens -ccontains 'SetResolution') { return }
    }
    $save = $write.Identifier.Text
    $load = $read.Identifier.Text
    $params = $write.ParameterList.Parameters
    if ($params.Count -gt 1 -or ($params.Count -and $params[0].Type.ToString() -cne 'int')) { return }
    $index = if ($params.Count) { $params[0].Identifier.Text }
    $arg = if ($index) { 'int ' + $index }
    $call = if ($index) { 'selected' }
    foreach ($name in @($list,$drop,$save,$load,$index)) {
        if ($name -and $name -cnotmatch '^[A-Za-z_][A-Za-z0-9_]*$') { return }
    }
    if (!(Test-MenuBody $write.Body $list $drop '') -or !(Test-MenuBody $read.Body $list $drop $save)) { return }
    # Events wired elsewhere cannot be replayed by a plain dropdown.
    $readCalls = @($read.Body.DescendantNodes() | Where-Object { $_.Kind().ToString() -eq 'InvocationExpression' } |
        ForEach-Object { $_.Expression.ToString() -creplace '^this\.','' })
    if ($readCalls -cnotcontains 'Screen.SetResolution' -and
        ($readCalls -cnotcontains $save -or $write.Body.ToString() -cnotmatch 'Screen\.SetResolution\s*\(')) { return }
    $keys = @($write.Body.DescendantNodes() | Where-Object {
        $_.Kind().ToString() -eq 'InvocationExpression' -and $_.Expression.ToString() -ceq 'PlayerPrefs.SetInt' -and
        $_.ArgumentList.Arguments.Count -eq 2 -and
        $_.ArgumentList.Arguments[1].Expression.ToString() -cin @($index,"$drop.value","this.$drop.value")
    } | ForEach-Object { $_.ArgumentList.Arguments[0].Expression })
    if ($keys.Count -ne 1) { return }
    $key = $keys[0].ToString()
    $constants = @{}
    foreach ($field in $fields) {
        if ($field.Declaration.Type.ToString() -cne 'string' -or $field.Modifiers.Text -cnotcontains 'const') { continue }
        foreach ($v in $field.Declaration.Variables) {
            if ($v.Initializer -and $v.Initializer.Value.Kind().ToString() -eq 'StringLiteralExpression') {
                $constants[$v.Identifier.Text] = $v.Initializer.Value.ToString()
            }
        }
    }
    if ($keys[0].Kind().ToString() -ne 'StringLiteralExpression' -and !$constants.ContainsKey($key)) { return }
    $get = @($read.Body.DescendantNodes() | Where-Object {
        $_.Kind().ToString() -eq 'InvocationExpression' -and $_.Expression.ToString() -ceq 'PlayerPrefs.GetInt' -and
        $_.ArgumentList.Arguments.Count -and $_.ArgumentList.Arguments[0].Expression.ToString() -ceq $key
    })
    if (!$get.Count) { return }
    $declare = foreach ($entry in $constants.GetEnumerator()) {
        if ($entry.Key -cmatch '^[A-Za-z_][A-Za-z0-9_]*$' -and
            ($read.Body.ToString().Contains($entry.Key) -or $write.Body.ToString().Contains($entry.Key))) {
            "private const string $($entry.Key) = $($entry.Value);"
        }
    }
    @"
public partial class AutoMenu
{
    private sealed class Callbacks
    {
        $($declare -join [Environment]::NewLine)
        public const string SavedPositionKey = $key;
        private $listType $list;
        private Dropdown $drop = new();
        public Callbacks(Mode[] options)
        {
            this.$list = options.Select(m => new Resolution(m.Width, m.Height)).$convert();
        }
        public void Choose(int selected) { this.$drop.value = selected; $save($call); }
        public int Reopen() { $load(); return this.$drop.value; }
        private void $save($arg) $($write.Body)
        private void $load() $($read.Body)
    }
}
"@
}

# Count all candidate owners before attempting extraction. One supported menu
# alongside a custom menu must never count as a pass for the whole project.
$paths = @($Files | Sort-Object -Unique)
if ($paths.Count -ne 1) { return }
$source = [IO.File]::ReadAllText($paths[0])
$root = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot()
if ($root.ContainsDiagnostics) { return }
$owners = @($root.DescendantNodes() | Where-Object {
    $_ -is [Microsoft.CodeAnalysis.CSharp.Syntax.TypeDeclarationSyntax] -and
        ($_.DescendantTokens().Text -join '') -match 'PlayerPrefs\.(?:Get|Set)Int\(|resolution(?:Dropdown|Idx|Index)|Screen\.SetResolution\('
})
if ($owners.Count -ne 1 -or $owners[0].Kind().ToString() -ne 'ClassDeclaration') { return }
# A patch on this type can change the list or selection without touching the save.
# Replaying just the game's two methods would miss the fix entirely.
$owner = $owners[0].Identifier.ValueText
$fix = if ($Sources) {
    Get-Content -LiteralPath $Sources
} else {
    Get-ChildItem -LiteralPath $ProjectDir -Filter '*.cs' -File -Recurse |
        Where-Object FullName -NotMatch '[/\\](obj|bin|libs|game_code)[/\\]' | ForEach-Object FullName
}
foreach ($path in $fix) {
    $source = [IO.File]::ReadAllText($path)
    if (!$source.Contains($owner) -or $source -notmatch 'Harmony|AccessTools') { continue }
    $tokens = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source).GetRoot().DescendantTokens().ValueText
    if ($tokens -ccontains $owner -and $tokens -match '^(Harmony\w*|AccessTools)$') { return }
}
$adapter = Get-MenuAdapter $owners[0]
if ($adapter) {
    (Get-Content -LiteralPath "$PSScriptRoot/AutoMenu.cs" -Raw) + [Environment]::NewLine + $adapter
}
