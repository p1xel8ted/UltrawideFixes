# Each process starts with a clean Harmony registry. Use the same build path as an existing fix.
$ErrorActionPreference = 'Stop'
foreach ($loader in 'Mono', 'IL2CPP') {
    dotnet build "$PSScriptRoot/LegacyHooks.csproj" "-p:Loader=$loader" -nologo
    if ($LASTEXITCODE) { throw "Legacy hook fixture failed to build for $loader." }
    foreach ($case in 'assembly', 'type', 'instance', 'processor', 'manual', 'failure', 'removed') {
        & "$PSScriptRoot/bin/Debug/net481/LegacyHooks.$loader.exe" $case
        if ($LASTEXITCODE) { throw "Legacy hooks failed for $loader ($case)." }
    }
}
