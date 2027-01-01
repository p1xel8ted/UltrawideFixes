# Test both templates with their BepInEx HarmonyX versions on Windows without launching Unity.
$ErrorActionPreference = 'Stop'
$failed = @()
foreach ($version in '2.7.0', '2.9.0', '2.10.2') {
    $loader = if ($version -eq '2.10.2') { 'IL2CPP' } else { 'Mono' }
    dotnet run --project "$PSScriptRoot/CanvasScalerTests.csproj" "--property:Loader=$loader" "--property:MonoHarmony=$version" -- "$version.0"
    if ($LASTEXITCODE -ne 0) { $failed += "$loader $version" }
}
if ($failed.Count) { throw "Canvas scaler tests failed for $($failed -join ', ')." }
