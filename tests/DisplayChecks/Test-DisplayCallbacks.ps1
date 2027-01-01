# Only exercise the affected fix. Builds never start games or change display settings.
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $ProjectFile,
    [string] $Sources
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/../../src")
$relative = [IO.Path]::GetRelativePath($root, $ProjectFile)
if ([IO.Path]::IsPathRooted($relative) -or $relative -match '^\.\.[\\/]') { return }
$game = ($relative -split '[\\/]')[0]
$project = [IO.Path]::GetFileNameWithoutExtension($ProjectFile)
$tests = Split-Path $PSScriptRoot
if ($project -eq 'CrowCountry' -and $game -eq 'CrowCountry') {
    & "$tests/CrowCountry/Test-CrowCountry.ps1"
}
if ($project -eq 'GestaltSteamCinder' -and $game -eq 'GestaltSteamCinder') {
    & "$tests/Gestalt/Test-NarrowRooms.ps1"
}

$known = 'Constance', 'ArkhamHorrorMothersEmbrace', 'ByeSweetCarole', 'TinyTerrysTurboTrip'
if ($game -notin $known -and $Sources) {
    # Avoid parsing unrelated projects. The evidence runner always checks the whole folder.
    $files = @(Get-Content -LiteralPath $Sources)
    if (!$files.Count -or !(Select-String -LiteralPath $files -SimpleMatch 'VideoPlayer','VideoAspectRatio' -Quiet)) { return }
}
$video = "$tests/VideoPlayback/Test-VideoPlayback.ps1"
$hook = & pwsh -NoProfile -NonInteractive -File $video -Game $game -Discover | ConvertFrom-Json
if ($LASTEXITCODE -or $hook.game -ne $game) { throw "Cannot check playback hooks for $game" }
if (!$hook.applicable) { return }
& pwsh -NoProfile -NonInteractive -File $video -SelfTest
if ($LASTEXITCODE) { throw "Playback self-test failed for $game" }
if ($hook.status -eq 'picture') {
    "$game needs a movie picture check in the display runner. No isolated buffer callback."
    return
}
& pwsh -NoProfile -NonInteractive -File $video -Game $game
# A prefix can leave a stale height for another owner to correct. Keep the build
# available for live measurements. Never treat that build as a playback pass.
if ($LASTEXITCODE) {
    Write-Output "VideoPlayback : warning UW002: $game playback callback failed or needs verification. Check the full-screen owner and fixed clips before release."
}
