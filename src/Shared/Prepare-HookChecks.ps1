#requires -Version 7
param([Parameter(Mandatory)][string] $Output)
$ErrorActionPreference = 'Stop'

# Use the Roslyn binaries already shipped with PowerShell. Match calls against
# reference metadata only. Nothing from the game or plugin is loaded or run.
$refs = @("$PSHOME/Microsoft.CodeAnalysis.dll", "$PSHOME/Microsoft.CodeAnalysis.CSharp.dll",
    'System.Collections.Immutable', 'System.Linq', 'System.Collections', 'System.Runtime')
Add-Type -Path "$PSScriptRoot/PrepareHookChecks.cs" -ReferencedAssemblies $refs -CompilerOptions /nowarn:1701
$count = [PrepareHookChecks]::Generate([IO.Path]::GetFullPath($Output), $PSScriptRoot)
if ($count) { Write-Output "Automatic Harmony registration checks added at $count installation site(s)." }
