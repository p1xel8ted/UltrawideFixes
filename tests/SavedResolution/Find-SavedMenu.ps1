# Look in the fix and refreshed Mono game code. Do not run the game or its initializers.
param(
    [Parameter(Mandatory)] [string] $ProjectDir,
    [string] $Sources,
    [string] $Libs
)
$ErrorActionPreference = 'Stop'

function Find-MenuFiles([string] $Folder) {
    if (!(Test-Path -LiteralPath $Folder -PathType Container)) { return }
    $rg = Get-Command rg -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($rg) {
        # A custom settings assembly can own the menu, even if Assembly-CSharp does not.
        Push-Location -LiteralPath $Folder
        try {
            $PSNativeCommandUseErrorActionPreference = $false
            & $rg.Source --no-config --no-ignore --files-with-matches -i -g '*.cs' -g '!**/{bin,obj,libs,game_code}/**' -g '!{UnityEngine*,Unity.*,System.*,mscorlib,netstandard}/**' -- 'resolution|dropdown|SaveSettings' . |
                ForEach-Object { [IO.Path]::GetFullPath($_, $Folder) }
            if ($LASTEXITCODE -gt 1) { throw "Could not scan $Folder for resolution menus." }
        } finally { Pop-Location }
    } else {
        $options = [IO.EnumerationOptions]@{ RecurseSubdirectories=$true; IgnoreInaccessible=$false; AttributesToSkip=[IO.FileAttributes]::ReparsePoint }
        foreach ($file in [IO.Directory]::EnumerateFiles($Folder, '*.cs', $options)) {
            $relative = [IO.Path]::GetRelativePath($Folder, $file)
            if ($relative -notmatch '(^|[/\\])(bin|obj|libs|game_code|UnityEngine[^/\\]*|Unity\.[^/\\]*|System\.[^/\\]*|mscorlib|netstandard)[/\\]') { $file }
        }
    }
}

function Find-IndexMenu([string[]] $Paths) {
    $menus = @()
    $persistence = @()
    $review = @()
    foreach ($path in $Paths) {
        $source = [IO.File]::ReadAllText($path)
        if ($source -notmatch 'resolution|dropdown|SaveSettings') { continue }
        if ($source -notmatch 'GetInt|SetInt|[Ss]ave|resolutionIndex|[Dd]ropdown|(?:List<|Screen\.)Resolution') { continue }
        # Roslyn tokens omit comments and inactive code. Keep keys only in preference calls.
        $tree = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source)
        $tokens = $tree.GetRoot().DescendantTokens()
        $text = $tokens.Text -join ''
        $list = $text -match '(?i)resolution(?:s\b|Dropdown|Texts|Options|\[\])|List<Resolution>|Screen\.resolutions|Dropdown\w*(?:resolution|displayMode)|SetResolution\('
        $key = $text -match 'GetInt\([^,)]*?(?:resolution[ _]?(?:idx|index)|(?:selected|saved|current)Resolution\b)'
        $field = $text -match '(?:saveData|SaveSettings|preferences|playerData|settings|settingsData)(?:\.\w+)*\.\w*resolution(?:index|idx)\b(?![!=]=)'
        $save = $text -match 'SetInt\([^,()]+,(?:[\w.]*resolution\w*\.value|[\w.]*resolution(?:Index|Idx))\)'
        $writeIndex = $text -match 'SetInt\([^,()]*resolution[ _]?(?:index|idx)[^,()]*,[a-z_][\w.]*\)'
        $editable = $text -match 'resolution\w*(?:dropdown|changed|selected)|dropdown\w*resolution'
        # A window-mode index next to width and height is a different setting.
        $indirect = $list -and $text -match 'SetInt\((?![^,]*(?:window|display[ _]?mode|fps|quality|fullscreen))([^,()]+),(?:index|idx|i|selected(?:Index)?|choice|[\w.]*dropdown\.value)\)' -and
            $text.Contains("GetInt($($Matches[1])")
        if ($list) { $menus += $path }
        if ($key -or $field -or $save -or $indirect -or ($writeIndex -and $editable)) { $persistence += $path }
        elseif ($writeIndex -or $text -match 'SaveSettings(?:\.\w+)*\.\w*resolutionIndex\b') { $review += $path }
    }
    if ($menus -and $persistence) { $persistence | Select-Object -Unique }
    elseif ($menus -and $review) {
        Write-Host "SavedResolution : warning UW003: Check for an editable saved list in $($review -join ', '). No restore callback identified."
    }
}

$fix = if ($Sources) { Get-Content -LiteralPath $Sources } else { Find-MenuFiles ([IO.Path]::GetFullPath($ProjectDir)) }
$hits = @(Find-IndexMenu $fix)
if ($hits.Count -eq 2 -and (Split-Path $ProjectDir -Leaf) -eq 'Hollowbody') {
    # GraphicOptions.Awake is redirected to SupportedResolutions, which removes
    # every size except the monitor's. Only refresh rates vary. Recheck on edits.
    $files = @('Patches.cs','Plugin.cs','Transpiler.cs' | ForEach-Object { Join-Path $ProjectDir $_ })
    if ($hits[0] -in $files -and $hits[1] -in $files -and !($files | Where-Object { $_ -notin $fix })) {
        $content = foreach ($file in $files) {
            [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText($file)).GetRoot().DescendantTokens().Text -join ' '
        }
        $hash = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes(($content -join '|')))
        if ([Convert]::ToHexString($hash) -eq 'FC454DB00ACC4CB6C9DBE0A3B9626917C2CFDFAD4DBE09238FF9328E400FD27A') {
            Write-Host 'Hollowbody offers a single resolution with different refresh rates.'
            $hits = @()
        }
    }
}
$hits
$game = Join-Path $Libs 'game_code'
if (!(Test-Path -LiteralPath $game)) {
    # A few games store build references in the csproj folder and game_code beside the solution.
    $game = Join-Path $ProjectDir '../libs/game_code'
}
Find-IndexMenu @(Find-MenuFiles ([IO.Path]::GetFullPath($game)))
