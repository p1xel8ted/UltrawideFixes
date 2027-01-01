# Each process starts with a clean Harmony registry. Use the same build path as an existing fix.
$ErrorActionPreference = 'Stop'
foreach ($version in '2.7.0', '2.9.0', '2.10.2') {
    $loader = if ($version -eq '2.10.2') { 'IL2CPP' } else { 'Mono' }
    dotnet build "$PSScriptRoot/LegacyHooks.csproj" "-p:Loader=$loader" "-p:MonoHarmony=$version" -nologo
    if ($LASTEXITCODE) { throw "Legacy hook fixture failed to build for $loader." }
    foreach ($case in 'assembly', 'batch', 'type', 'instance', 'processor', 'manual', 'failure', 'partial', 'logger', 'transpiler', 'removed') {
        & "$PSScriptRoot/bin/Debug/net481/LegacyHooks.$loader.exe" $case "$version.0"
        if ($LASTEXITCODE) { throw "Legacy hooks failed for $loader ($case)." }
    }
}
