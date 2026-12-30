#requires -Version 7.2
param(
    [string] $PlayniteDir = "$env:LOCALAPPDATA\Playnite",
    [string] $ConfigDir = "$env:APPDATA\Playnite",
    [uri] $WorkerOrigin,
    [switch] $RotateToken
)

$ErrorActionPreference = 'Stop'
$settings = Join-Path $env:LOCALAPPDATA 'UltrawideRequests'
$credential = Join-Path $settings 'library.dpapi'
$extension = Join-Path $ConfigDir 'Extensions\UltrawideLibrary_315bc76d-a6ef-4303-92cc-b9b455246047'
if (Get-Process -Name Playnite.DesktopApp, Playnite.FullscreenApp -ErrorAction SilentlyContinue) {
    throw 'Exit Playnite before installing the extension.'
}
if (!(Test-Path -LiteralPath "$PlayniteDir\Playnite.SDK.dll") -or !(Test-Path -LiteralPath "$ConfigDir\config.json")) {
    throw 'Run the Playnite setup wizard first.'
}
if ($RotateToken) {
    if (!$WorkerOrigin.IsAbsoluteUri -or $WorkerOrigin.Scheme -ne 'https' -or $WorkerOrigin.UserInfo -or
        $WorkerOrigin.PathAndQuery -ne '/' -or $WorkerOrigin.Fragment) {
        throw 'Use the HTTPS Worker origin without a path, query or fragment.'
    }
    $worker = Join-Path $PSScriptRoot '..\worker'
    $live = Get-Content -LiteralPath "$worker\wrangler.live.json" -Raw | ConvertFrom-Json
    if ($live.name -ne 'ultrawide-requests' -or $WorkerOrigin.Host -notlike 'ultrawide-requests.*.workers.dev') {
        throw 'Check the Ultrawide Requests Worker name, origin and live configuration.'
    }
} elseif (!(Test-Path -LiteralPath $credential)) {
    throw 'For a new Windows account, specify -RotateToken and -WorkerOrigin to provision the upload credential.'
}

dotnet build "$PSScriptRoot\UltrawideLibrary.csproj" -c Release "-p:PlayniteDir=$PlayniteDir"
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
if ($RotateToken) {
    [IO.Directory]::CreateDirectory($settings) | Out-Null
    $token = [Convert]::ToHexString([Security.Cryptography.RandomNumberGenerator]::GetBytes(32))
    $endpoint = [uri]::new($WorkerOrigin, '/admin/library')
    $protected = [Security.Cryptography.ProtectedData]::Protect(
        [Text.Encoding]::UTF8.GetBytes("$endpoint`n$token"), $null, [Security.Cryptography.DataProtectionScope]::CurrentUser)
    Push-Location $worker
    try {
        $token | npx --no-install wrangler secret put LIBRARY_SYNC_TOKEN -c wrangler.live.json
        if ($LASTEXITCODE -ne 0) { throw 'Could not configure the Worker upload credential.' }
        [IO.File]::WriteAllBytes($credential, $protected)
    } finally {
        Pop-Location
    }
}

[IO.Directory]::CreateDirectory($extension) | Out-Null
$built = Join-Path $PSScriptRoot 'bin\Release\net481'
Copy-Item -LiteralPath "$built\UltrawideLibrary.dll", "$built\extension.yaml" -Destination $extension
Write-Output 'Installed Ultrawide Requests. Start Playnite and update the game library.'
