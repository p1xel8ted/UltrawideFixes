#requires -Version 7.5
# Run in a fresh pwsh process. The fixture uses Roslyn bundled with PowerShell.
[CmdletBinding()]
param(
    [string] $Game,
    [switch] $Discover,
    [switch] $PictureOnly,
    [string] $DiscoveryRoot,
    [switch] $SelfTest,
    [string] $Evidence,
    [string] $Build
)
$ErrorActionPreference = 'Stop'
$known = 'Constance', 'ArkhamHorrorMothersEmbrace', 'ByeSweetCarole', 'TinyTerrysTurboTrip'
if ($DiscoveryRoot -and !$Discover) { throw 'A different checkout is only allowed for discovery' }
$src = if ($DiscoveryRoot) { Get-Item -LiteralPath "$DiscoveryRoot/src" } else { Get-Item -LiteralPath "$PSScriptRoot/../../src" }

# A synced folder can carry ReparsePoint without redirecting anywhere.
# Skip actual links, and prune generated trees before reading any source.
function Get-PlaybackSources([IO.DirectoryInfo]$Folder) {
    foreach ($file in $Folder.EnumerateFiles()) {
        if (!$file.LinkTarget -and $file.Extension -in '.cs','.cpp','.h','.hpp') { $file }
    }
    foreach ($child in $Folder.EnumerateDirectories()) {
        if ($child.Name -in 'libs','obj','bin','game_code','decompiled_code','vendor','minhook','tests' -or $child.LinkTarget) { continue }
        Get-PlaybackSources $child
    }
}

function Find-PlaybackHook([string]$Name) {
    $folder = $src.GetDirectories() | Where-Object Name -eq $Name
    if (!$folder -or $folder.LinkTarget) {
        throw "Expected a game folder under src: $Name"
    }
    $info = [ordered]@{game=$folder.Name; applicable=($Name -in $known); sourceSha256=$null; source=$null; line=0; status='none'}
    $pictures = @{}
    $candidates = foreach ($file in (Get-PlaybackSources $folder)) {
        $relative = [IO.Path]::GetRelativePath($src.Parent.FullName, $file.FullName).Replace('\','/')
        $bytes = [IO.File]::ReadAllBytes($file.FullName)
        $source = [Text.Encoding]::UTF8.GetString($bytes).TrimStart([char]0xfeff)
        if ($PictureOnly) {
            $pictures[$relative] = [Convert]::ToHexStringLower([Security.Cryptography.SHA256]::HashData($bytes))
        }
        if ($file.Extension -ne '.cs') {
            # Only strong movie layout hints. A startup skip or a decoder DLL name is insufficient.
            $code = $source -replace '(?s)/\*.*?\*/|//[^\r\n]*',''
            if ($code -match 'FullScreen(Video|Movie)|VideoAspectRatio|(?:Fit|Scale|Center)(?:Video|Movie)\b' -or
                ($code -match '\bstruct\s+(Movie|Video)\b' -and $code -match '\bFit\s*\(') -or
                ($code -match '\b(?:g_)?inVideo\b' -and $code -match 'DrawSurfaceStretched') -or
                ($code -cmatch '"VideoPlayer"' -and $code -cmatch '"set_aspectRatio"')) {
                $pictures[$relative] = [Convert]::ToHexStringLower([Security.Cryptography.SHA256]::HashData($bytes))
            }
            continue
        }
        if ($source -cnotmatch 'VideoPlayer|VideoAspectRatio') { continue }

        $tree = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText($source)
        $root = $tree.GetRoot()
        if ($root.DescendantTokens().ValueText -ccontains 'VideoAspectRatio') {
            $pictures[$relative] = [Convert]::ToHexStringLower([Security.Cryptography.SHA256]::HashData($bytes))
        }
        foreach ($method in $root.DescendantNodes()) {
            if ($method -isnot [Microsoft.CodeAnalysis.CSharp.Syntax.MethodDeclarationSyntax]) { continue }
            $attrs = (@($method.Parent.AttributeLists) + @($method.AttributeLists) -join '') -replace '\s',''
            $params = $method.ParameterList.ToString() -replace '\s',''
            if ($attrs -cnotmatch 'VideoPlayer' -and $params -cnotmatch 'VideoPlayer') { continue }
            if ($attrs -cnotmatch '\bVideoPlayer\.Play\b|"Play"' -and
                $method.Identifier.ValueText -cnotmatch '^(VideoPlayer_)?Play(_|$)') { continue }
            # A UI scale patch can guard on a target's presence without ever sizing the texture.
            $tokens = ($method.DescendantTokens().Text -join '') -creplace 'if\(!__instance\.targetTexture\)return;', ''
            if ($tokens -notmatch 'targetTexture|RenderTexture|Resize') { continue }
            $supported = !$root.ContainsDiagnostics -and $method.Body -and
                $attrs -cmatch 'HarmonyPatch\(typeof\(VideoPlayer\),(nameof\(VideoPlayer\.Play\)|"Play")\)' -and
                ($attrs -cmatch 'HarmonyPrefix\b' -or $method.Identifier.ValueText -ceq 'Prefix') -and
                $method.ParameterList.Parameters.Count -eq 1 -and
                $method.ParameterList.Parameters[0].Type.ToString() -ceq 'VideoPlayer' -and
                $method.ParameterList.Parameters[0].Identifier.ValueText -ceq '__instance' -and
                $method.ParameterList.Parameters[0].Modifiers.Count -eq 0 -and $method.ReturnType.ToString() -ceq 'void' -and
                $method.Modifiers.ValueText -ccontains 'static'
            [pscustomobject]@{
                path=$relative; hash=[Convert]::ToHexStringLower([Security.Cryptography.SHA256]::HashData($bytes))
                line=1+$method.Identifier.GetLocation().GetLineSpan().StartLinePosition.Line
                supported=$supported; body=[string]$method.Body
            }
        }
    }
    if (@($candidates).Count -eq 0) {
        if ($info.applicable) { $info.status = 'missing' }
        elseif ($pictures.Count) {
            $paths = @($pictures.Keys | Sort-Object -CaseSensitive)
            $info.applicable = $true
            $info.status = 'picture'
            $info.source = $paths -join ', '
            $info.sourceSha256 = $pictures[$paths[0]]
            if ($paths.Count -gt 1) {
                $list = foreach ($path in $paths) { "$path $($pictures[$path])" }
                $data = [Text.Encoding]::UTF8.GetBytes($list -join [char]10)
                $info.sourceSha256 = [Convert]::ToHexStringLower([Security.Cryptography.SHA256]::HashData($data))
            }
        }
    } elseif (@($candidates).Count -ne 1) {
        $info.applicable = $true
        $info.status = 'unsupported'
        $info.source = $candidates.path -join ', '
    } else {
        $info.applicable = $true
        $info.source = $candidates.path
        $info.sourceSha256 = $candidates.hash
        $info.line = $candidates.line
        $info.status = if (!$candidates.supported) { 'unsupported' } elseif ($Name -in $known) { 'ready' } else { 'unclassified' }
    }
    [pscustomobject]@{info=$info; body=$candidates.body}
}

function Invoke-PlaybackHook([string]$Body, [bool]$FixedClip, [string]$Title) {
    $fixture = Get-Content -Raw -LiteralPath "$PSScriptRoot/VideoFixture.cs"
    $namespace = 'Playback' + [guid]::NewGuid().ToString('N')
    $types = Add-Type -PassThru -TypeDefinition @"
namespace $namespace {
$fixture
public static class Adapter {
    static void Play(VideoPlayer __instance) $Body
    public static string[] Run(bool fixedClip, string game) => Playback.Check(Play, fixedClip, game);
}
}
"@
    $adapter = $types | Where-Object Name -eq Adapter
    $adapter::Run($FixedClip, $Title)
}

function Test-Detector {
    $good = @'
    {
        if (__instance.name == "video_Desc") return;
        __instance.aspectRatio = VideoAspectRatio.FitVertically;
        var t = __instance.targetTexture;
        if (__instance.renderMode != VideoRenderMode.RenderTexture || t == null) return;
        if (t.width == Screen.width && t.height == Screen.height) return;
        t.Release();
        t.width = Screen.width;
        t.height = Screen.height;
        t.Create();
    }
'@
    $cases = @{
        clean=$good
        height=$good.Replace(' && t.height == Screen.height', '')
        width=$good.Replace('t.width == Screen.width && ', '')
        matching=$good.Replace('t.height == Screen.height', 't.height == Screen.height && t.releases != 0')
        fixed=$good.Replace('video_Desc','other')
        camera=$good.Replace('__instance.renderMode != VideoRenderMode.RenderTexture || ', '')
    }
    foreach ($entry in $cases.GetEnumerator()) {
        $rows = @(Invoke-PlaybackHook $entry.Value $true)
        $failed = @($rows -like 'FAIL *')
        $expected = if ($entry.Key -eq 'clean') { 0 } else { 1 }
        if ($rows.Count -ne 7 -or $failed.Count -ne $expected -or ($expected -and $failed[0] -notlike "FAIL $($entry.Key) *")) {
            throw "Detector missed $($entry.Key): $rows"
        }
        "PASS detector $($entry.Key) ($expected expected failures)"
    }
    $window = @(Invoke-PlaybackHook $good $true 'Constance')
    if (!($window -like 'FAIL width *') -or !($window -like 'FAIL height *')) {
        throw "Wrong sizing source went undetected: $window"
    }
    "PASS detector wrong window size"
}

try {
    if ($SelfTest) {
        if ($Game -or $Discover -or $Evidence -or $Build -or $PictureOnly) { throw 'Use -SelfTest alone' }
        Test-Detector
        . "$PSScriptRoot/Test-Picture.ps1"
        exit 0
    }
    if (($Discover -or $Evidence -or $Build -or $PictureOnly) -and !$Game) { throw 'Specify -Game for discovery or playback evidence' }
    if ($Discover -and ($Evidence -or $Build)) { throw 'Discovery and playback comparison are separate runs' }
    if ([bool]$Evidence -ne [bool]$Build) { throw 'Specify both -Evidence and -Build' }

    $exitCode = 0
    $games = if ($Game) { $Game } else { $known }
    foreach ($name in $games) {
        $hook = Find-PlaybackHook $name
        $info = $hook.info
        if ($Discover) {
            $info | ConvertTo-Json -Compress
            exit 0
        }
        if (!$info.applicable) {
            if ($Evidence) { throw "No playback hook found for $name" }
            "N/A $name has no VideoPlayer.Play texture resize hook"
            continue
        }
        if ($info.status -in 'missing','unsupported') {
            "UNVERIFIED $name $($info.status) playback hook $($info.source)"
            $exitCode = 2
            continue
        }
        "$name $($info.source):$($info.line) sha256=$($info.sourceSha256)"
        if ($info.status -eq 'picture' -and !$Evidence) {
            "UNVERIFIED $name requires movie geometry from the display runner"
            $exitCode = 2
            continue
        }
        $rows = @()
        if ($Evidence) {
            . "$PSScriptRoot/Compare-Playback.ps1"
            $rows += @(Compare-Playback $info $Evidence $Build)
        }
        # A new game's owner is established only by running both checks together.
        if (!$Evidence -or $info.status -eq 'unclassified') {
            $rows += @(Invoke-PlaybackHook $hook.body ($name -eq 'Constance' -or $hook.body.Contains('"video_Desc"')) $info.game)
            if (!$Evidence -and $info.status -eq 'unclassified') {
                "UNVERIFIED $name needs a verified full-screen owner and fixed-size controls"
                $exitCode = 2
            }
        }
        $rows
        if (!$rows.Count) { throw "No tests ran for $name" }
        if ($rows -like 'FAIL *') { $exitCode = [Math]::Max(1,$exitCode) }
    }
    exit $exitCode
} catch {
    Write-Output "UNVERIFIED $($_.Exception.Message)"
    exit 2
}
