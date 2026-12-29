# BepInEx IL2CPP reference checks

The build checks the evaluated references before assembly resolution and compilation.
An intact legacy set without a valid record reports **unverified** and can compile.
Missing, incomplete or stale sets stop the build. The check never starts a game,
changes the references or touches the loader's marker.

For an already planned generation, use the same project, configuration and temporary
observation path on both sides of the launch. Run After only once the successful
run has finished writing its disk log.

```powershell
$observation = Join-Path $env:TEMP ([IO.Path]::GetRandomFileName())
$observer = 'src/Interop/Provenance.ps1'
pwsh -NoProfile -File $observer -Project $project -Phase Before -Observation $observation
# Existing launch workflow runs here. Stop on failure.
pwsh -NoProfile -File $observer -Project $project -Phase After -Observation $observation
```

Both calls accept `-Configuration` and `-LogPath`. A startup that reused old
DLLs, missing log evidence or a failed generation cannot create a record.
The observer requires the configured BepInEx output path to agree with the
project. Use `GameDataPath` in Environment.props for ambiguous data folders.
For a game without Assembly-CSharp.dll, set `InteropExpectedAssemblies` to
the required game DLL filenames separated by pipes. The build compares every
DLL against the observed set in `%LOCALAPPDATA%\UltrawideFixes\Interop`.

Run `pwsh -NoProfile -File src/Interop/Test-Provenance.ps1` from the checkout.
