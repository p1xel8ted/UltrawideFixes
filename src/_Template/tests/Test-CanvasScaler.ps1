# Test both templates with their BepInEx HarmonyX versions on Windows without launching Unity.
$ErrorActionPreference = 'Stop'
$failed = @()
foreach ($loader in 'Mono', 'IL2CPP') {
    dotnet run --project "$PSScriptRoot/CanvasScalerTests.csproj" "--property:Loader=$loader"
    if ($LASTEXITCODE -ne 0) { $failed += $loader }
}
if ($failed.Count) { throw "Canvas scaler tests failed for $($failed -join ', ')." }
