# IL2CPP references

Every BepInEx IL2CPP build checks the generated DLLs before compilation. Missing, incomplete or changed sets stop the build. A legacy set without evidence is reported as unverified. Checking does not launch a game, change a loader file or mark old output as current.

To check without compiling, run the following from the checkout root with the actual project file.

~~~powershell
pwsh -NoProfile -File src/Interop/Provenance.ps1 -Project $project
~~~

For initial generation or regeneration, wrap the existing approved setup run once. The script block must wait for startup, complete normal shutdown and throw on failure. Use the configuration that selects the IL2CPP build. Supply a custom loader log with -LogPath if needed.

~~~powershell
& ./src/Interop/Invoke-Generation.ps1 -Project $project -RunSetup {
    & $setupRunner
    if ($LASTEXITCODE) { throw 'Setup failed' }
}
~~~

The wrapper checks the inputs before and after the run. A new generation log, fresh DLLs and a fresh loader marker are required to save fingerprints under %LOCALAPPDATA%\UltrawideFixes\Interop. An ordinary launch that reuses files cannot certify them. Keep an old set for inspection when the evidence differs.

The check uses the evaluated project paths and the loader configuration. For nonstandard layouts set GameDataPath and BepInExPath in local Environment.props. Set InteropExpectedAssemblies to a pipe-separated list of required DLL names for games with custom assemblies. The project path must agree with the configured BepInEx output path.

Run `pwsh -NoProfile -File src/Interop/Test-Provenance.ps1` for the offline tests.
