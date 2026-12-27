param([Parameter(Mandatory)][string]$GamePath)
$ErrorActionPreference = 'Stop'
$game = (Resolve-Path -LiteralPath $GamePath).Path
if (!(Test-Path -LiteralPath "$game\Brotato.pck")) { throw 'Select the Brotato game folder.' }
$cfg = Join-Path $game 'override.cfg'
$entry = 'UltrawideFix="*' + $game.Replace('\','/') + '/UltrawideFix.gd"'
$content = "[autoload]`n$entry"
if ((Test-Path -LiteralPath $cfg) -and (Get-Content -LiteralPath $cfg -Raw).Trim() -cne $content) {
    throw "Existing override.cfg detected. Merge $entry under [autoload] manually."
}
foreach ($file in 'UltrawideFix.gd','UltrawideFix.shader') {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $game
    Get-FileHash -LiteralPath (Join-Path $game $file)
}
[IO.File]::WriteAllText($cfg, $content + "`n")
