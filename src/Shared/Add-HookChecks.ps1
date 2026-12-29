# Optional for explicit, feature-specific checks. Normal builds automatically
# check older Harmony calls, including projects that only link this file.
#requires -Version 7
param([Parameter(Mandatory)][string] $Project)
$ErrorActionPreference = 'Stop'
$file = Get-Item -LiteralPath $Project
if ($file.Extension -ne '.csproj') { throw 'Pass one BepInEx .csproj file.' }
$source = (Get-Item -LiteralPath "$PSScriptRoot/HookChecks.cs").FullName
$relative = [IO.Path]::GetRelativePath($file.DirectoryName, $source).Replace('\', '/')
if ([IO.Path]::IsPathRooted($relative)) { throw 'The project and helper must share a drive.' }

$text = [IO.File]::ReadAllText($file.FullName)
$xml = [xml]$text
$existing = $xml.SelectNodes('//Compile[@Include]') | Where-Object {
    $_.Include.Replace('\', '/') -eq $relative
}
if ($existing) {
    Write-Output 'HookChecks.cs already linked. Automatic checks continue until you declare the required callbacks.'
    return
}
if ($text -match 'HookChecks\.cs' -or (Test-Path -LiteralPath "$($file.DirectoryName)/HookChecks.cs")) {
    throw 'Review the existing HookChecks.cs reference before linking shared code.'
}
if ($text -notmatch 'BepInEx' -or $text -match 'MelonLoader' -or $text -notmatch '</Project>\s*$') {
    throw 'Expected a BepInEx project. For multi-loader projects link HookChecks.cs only in the BepInEx configuration.'
}
$nl = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }
$include = [Security.SecurityElement]::Escape($relative)
$group = @(
    '    <ItemGroup>'
    "        <Compile Include=""$include"" Link=""HookChecks.cs"" />"
    '    </ItemGroup>'
    ''
) -join $nl
$updated = $text.Insert($text.LastIndexOf('</Project>'), $group)
$null = [xml]$updated
$utf8 = [Text.UTF8Encoding]::new([IO.File]::ReadAllBytes($file.FullName)[0] -eq 0xEF)
[IO.File]::WriteAllText($file.FullName, $updated, $utf8)
Write-Output 'Linked HookChecks.cs for explicit callback checks (see _Template and YesYourGraceSnowfall).'
