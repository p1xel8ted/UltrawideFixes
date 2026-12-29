# Run in a clean pwsh process. All loader files, output and proof live under a private fixture.
$ErrorActionPreference = 'Stop'
$temp = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName
$root = Join-Path $temp "Interop & tests $([guid]::NewGuid())"
$game = Join-Path $root 'game'
$bep = Join-Path $game 'BepInEx'
$data = Join-Path $game 'My Game_Data'
$base = Join-Path $game 'My Game cache'
$output = Join-Path $base 'interop'
$marker = Join-Path $output 'assembly-hash.txt'
$meta = Join-Path $data 'custom.dat'
$log = Join-Path $bep 'LogOutput.log'
$cfg = Join-Path $bep 'config/BepInEx.cfg'
$project = Join-Path $root 'Test/Test/Test.csproj'
$store = Join-Path $root 'local'
$obs = Join-Path $root 'start.json'
$files = 'Il2Cppmscorlib','UnityEngine.CoreModule','Assembly-CSharp','GameLogic'
$env:LOCALAPPDATA = $store
$env:BEPINEX_GAME_ASSEMBLY_PATH = Join-Path $game 'custom binary.dll'
$env:UW_Project = $project
$env:UW_Game = $game
$env:UW_Interop = $output
$env:UW_Observation = $obs
$env:UW_Log = $log
$env:UW_Bep = $env:UW_Required = $env:UW_Data = $null

function Test-Result($phase, $expected, [switch] $ProjectMode) {
    $result = if ($ProjectMode) {
        pwsh -NoProfile -File "$PSScriptRoot/Provenance.ps1" -Project $project -Phase $phase -Observation $obs
    } else {
        pwsh -NoProfile -File "$PSScriptRoot/Inspect.ps1" -Phase $phase
    }
    $code = $LASTEXITCODE
    $ok = $expected -match '^(captured|recorded|match|unverified)'
    if (($code -eq 0) -ne $ok -or ($result -join ' ') -notmatch "IL2CPP interop $expected") {
        throw "Expected $phase $expected, got $code $result"
    }
    Write-Host "$phase $(@($result)[0])"
}

function Write-Generation {
    foreach ($name in $files) {
        [IO.File]::WriteAllBytes("$output/$name.dll", [IO.File]::ReadAllBytes("$root/$name.dll"))
    }
    [IO.File]::WriteAllText($marker, 'loader-owned')
    [IO.File]::WriteAllText($log, $success)
}

try {
    foreach ($dir in $store,$data,"$bep/core","$bep/config","$base/unity-libs") { [void][IO.Directory]::CreateDirectory($dir) }
    # Invoke CoreCompile directly with missing references. Reaching the compiler is a regression.
    foreach ($p in 'NIMRODS/NIMRODS/NIMRODS',
        'HerosAdventureRoadToPassion/HerosAdventureRoadToPassion/HerosAdventureRoadToPassion') {
        $messages = dotnet msbuild "$PSScriptRoot/../$p.csproj" -nologo -t:CoreCompile "-p:InteropPath=$output" -p:SkipCompilerExecution=true
        if (!$LASTEXITCODE -or ($messages -join ' ') -notmatch 'IL2CPP interop missing') { throw "Missing guard for $p : $messages" }
        Write-Host "Guard ran before CoreCompile for $p"
    }
    foreach ($p in 'Broforce','DrovaForsakenKin') {
        $config = if ($p -eq 'Broforce') { 'Debug' } else { 'MelonLoader' }
        $messages = dotnet msbuild "$PSScriptRoot/../$p/$p/$p.csproj" -nologo -t:CheckInteropProvenance "-p:Configuration=$config"
        if ($LASTEXITCODE -or ($messages -join ' ') -match 'IL2CPP interop') { throw "Unexpected guard for $p : $messages" }
        Write-Host "Skipped $p $config"
    }
    Copy-Item -LiteralPath "$PSScriptRoot/../Directory.Build.props" -Destination $root
    [void][IO.Directory]::CreateDirectory("$root/Interop")
    Copy-Item "$PSScriptRoot/Inspect.ps1","$PSScriptRoot/Provenance.targets" -Destination "$root/Interop"
    [void][IO.Directory]::CreateDirectory((Split-Path $project))
    Copy-Item "$PSScriptRoot/../zip.target" -Destination $root
    Copy-Item "$PSScriptRoot/../_Template/IL2CPP/__Name__/__Name__.csproj" -Destination $project
    $escaped = [Security.SecurityElement]::Escape($game)
    [IO.File]::WriteAllText("$root/Test/Test/Environment.props", @"
<Project>
  <PropertyGroup>
    <GamePath>$escaped</GamePath>
    <InteropPath>`$(GamePath)\My Game cache\interop</InteropPath>
  </PropertyGroup>
</Project>
"@)
    [IO.File]::WriteAllText($cfg, @'
[IL2CPP]
IL2CPPInteropAssembliesPath = {BepInEx}/../{ProcessName} cache
GlobalMetadataPath = {GameDataPath}/custom.dat
'@)
    $sdk = dotnet --list-sdks | Select-Object -Last 1
    if ($sdk -notmatch '^(\S+) \[(.+)\]') { throw 'No dotnet SDK' }
    $compiler = Join-Path $Matches[2] "$($Matches[1])/Roslyn/bincore/csc.dll"
    [IO.File]::WriteAllText("$root/fixture.cs", '[assembly:System.Reflection.AssemblyVersion("1.2.3.4")] [assembly:System.Reflection.AssemblyInformationalVersion("2020.3.13.9681375")] public class Fixture {}')
    foreach ($name in $files) {
        dotnet $compiler /nologo /target:library "/reference:$([object].Assembly.Location)" "/out:$root/$name.dll" "$root/fixture.cs"
        if ($LASTEXITCODE) { throw 'Fixture compilation failed' }
    }
    foreach ($name in 'BepInEx.Unity.IL2CPP','Cpp2IL.Core','LibCpp2IL','Il2CppInterop.Generator') {
        [IO.File]::Copy("$root/GameLogic.dll", "$bep/core/$name.dll")
    }
    [IO.File]::Copy("$root/GameLogic.dll", "$game/UnityPlayer.dll")
    [IO.File]::Copy("$root/UnityEngine.CoreModule.dll", "$base/unity-libs/UnityEngine.CoreModule.dll")
    [IO.File]::WriteAllText($env:BEPINEX_GAME_ASSEMBLY_PATH, 'binary')
    [IO.File]::WriteAllText($meta, 'metadata')
    $manager = Join-Path $data 'globalgamemanagers'
    $header = ([char]0).ToString() * 0x30
    [IO.File]::WriteAllText($manager, "unrelated 2020.3.13f1c1$([char]0)")
    Test-Result Before 'failed.*No matching Unity'
    [IO.File]::WriteAllText($manager, $header + "2020.3.131f1$([char]0)")
    Test-Result Before 'failed.*No matching Unity'
    [IO.File]::WriteAllText($manager, $header + "2020.3.13f1c1$([char]0)")
    $success = @"
[Message: Preloader] BepInEx 6 - My Game
[Info   :   BepInEx] Running under Unity 2020.3.13f1c1
[Message:InteropManager] Running Cpp2IL to generate dummy assemblies from $meta
[Info   :InteropManager] Generating interop assemblies
[Info   :Il2CppInteropGen] Done!
[Message:   BepInEx] Chainloader initialized
"@
    Test-Result Check missing -ProjectMode
    Test-Result Before captured -ProjectMode
    [void][IO.Directory]::CreateDirectory($output)
    Test-Result Check incomplete
    Write-Generation
    Test-Result Check unverified
    [IO.File]::WriteAllText($log, $success.Replace('13f1c1','13f1c1.1'))
    Test-Result After 'failed.*generation evidence'
    [IO.File]::WriteAllText($log, $success)
    Test-Result After recorded -ProjectMode
    $proof = (Get-ChildItem "$store/UltrawideFixes/Interop/*.json").FullName
    $hash = (Get-FileHash -LiteralPath $proof).Hash
    $stamp = [IO.File]::GetLastWriteTimeUtc($marker)
    Test-Result Check match -ProjectMode
    Test-Result After failed
    [IO.File]::WriteAllText($manager, $header + "2020.3.13f1c2$([char]0)")
    Test-Result Check 'stale.*UnityVersion' -ProjectMode
    [IO.File]::WriteAllText($manager, $header + "2020.3.13f1c1$([char]0)")
    foreach ($path in $meta,$env:BEPINEX_GAME_ASSEMBLY_PATH,"$game/UnityPlayer.dll","$bep/core/Cpp2IL.Core.dll",
        "$base/unity-libs/UnityEngine.CoreModule.dll","$output/GameLogic.dll",$cfg) {
        $original = [IO.File]::ReadAllBytes($path)
        $time = [IO.File]::GetLastWriteTimeUtc($path)
        [IO.File]::AppendAllText($path, $(if ($path -eq $cfg) { [Environment]::NewLine + 'ScanMethodRefs = false' } else { 'x' }))
        [IO.File]::SetLastWriteTimeUtc($path, $time)
        Test-Result Check stale
        [IO.File]::WriteAllBytes($path,$original)
    }
    [IO.File]::WriteAllText("$bep/DeobfuscationMap.csv.gz", 'map')
    Test-Result Check stale
    [IO.File]::Delete("$bep/DeobfuscationMap.csv.gz")
    [IO.File]::Delete("$base/unity-libs/UnityEngine.CoreModule.dll")
    Test-Result Check incomplete
    [IO.File]::Copy("$root/UnityEngine.CoreModule.dll", "$base/unity-libs/UnityEngine.CoreModule.dll")
    [IO.File]::Copy("$root/GameLogic.dll", "$output/Unexpected.dll")
    Test-Result Check incomplete
    [IO.File]::Delete("$output/Unexpected.dll")
    [IO.File]::Delete("$output/GameLogic.dll")
    Test-Result Check incomplete -ProjectMode
    [IO.File]::WriteAllText("$output/GameLogic.dll",'invalid')
    Test-Result Check incomplete
    if ([IO.File]::GetLastWriteTimeUtc($marker) -ne $stamp) { throw 'Check touched loader marker' }

    [IO.File]::Delete($obs)
    Test-Result Before captured
    Test-Result After incomplete
    Write-Generation
    Test-Result After 'failed.*fresh Cpp2IL'
    [IO.File]::AppendAllText($log, $success + '[Error:InteropManager] Failed to generate Il2Cpp interop assemblies')
    Test-Result After 'failed.*Generation failed'
    [IO.File]::WriteAllText($log, $success.Replace('6 -','6.1 -').Replace('Generating interop assemblies','Skipped'))
    Test-Result After 'failed.*generation evidence'
    [IO.File]::WriteAllText($log, $success.Replace('6 -','6.1 -'))
    [IO.File]::SetLastWriteTimeUtc("$output/GameLogic.dll", $stamp)
    Test-Result After 'failed.*fresh write'
    Write-Generation
    [IO.File]::WriteAllText($log, $success.Replace('6 -','6.1 -'))
    [IO.File]::SetLastWriteTimeUtc($marker, $stamp)
    Test-Result After 'failed.*marker'
    [IO.File]::AppendAllText($meta,'!')
    Test-Result After 'failed.*Inputs changed'
    if ((Get-FileHash -LiteralPath $proof).Hash -ne $hash) { throw 'Failed generation replaced proof' }
    # The ordinary setup wrapper must only record a successful, fresh generation.
    try {
        & "$PSScriptRoot/Invoke-Generation.ps1" -Project $project -RunSetup { throw 'Setup interrupted' }
        throw 'Setup failure was ignored'
    } catch { if ($_.Exception.Message -ne 'Setup interrupted') { throw } }
    if ((Get-FileHash -LiteralPath $proof).Hash -ne $hash) { throw 'Setup failure replaced proof' }
    & "$PSScriptRoot/Invoke-Generation.ps1" -Project $project -RunSetup { Write-Generation }
    if ((Get-FileHash -LiteralPath $proof).Hash -eq $hash) { throw 'Setup did not record new evidence' }
    Test-Result Check match -ProjectMode
    [IO.File]::WriteAllText($proof,'{')
    Test-Result Check unverified
    Write-Host 'Interop tests passed'
} finally {
    if ($root -and (Split-Path $root -Leaf) -like 'Interop & tests *') { Remove-Item -LiteralPath $root -Recurse -Force }
}
