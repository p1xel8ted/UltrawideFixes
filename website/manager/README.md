# Check local Steam installs

From the repository root in Windows PowerShell 7.2 or later, run

```powershell
$projects = ./website/manager/Get-InstalledProjects.ps1
$projects | Format-Table Game, Project, Status, Installed, Published
$projects | Where-Object Status -eq Older | Select-Object Game, Project, Url
```

The scanner reads Steam's library list, game manifests and file version resources.
It fetches the public project registry once. No local paths or inventory are sent.
It does not launch games, load plugins, download packages or modify installations.

Use `-Library 'D:\SteamLibrary'` to select a library root containing `steamapps`.
Pass `-RegistryFile website/_site/project-registry.json` to use a local website build offline.
Run `./website/manager/Test-InstalledProjects.ps1` for isolated fixture checks.

## Reading the results

Each row is an available project for a Steam app with a manifest and an existing
game folder. Detection compares normalized game and project names against DLLs
in BepInEx/plugins or Mods and ASIs in the game root. The file list is a hint.
Custom filenames, other stores and nonstandard folders can be missed.

- **Current**, **Newer** and **Older** compare numeric file versions to one
  distinct published version. These describe versions only, not compatibility.
- **Loader only** reports the BepInEx core version. Pack revisions can differ.
- **Unknown version** includes native files without version metadata and
  projects with different package versions.
- **Multiple matches** and **Check loader** require inspection. Check the Files
  column and project instructions before making changes.
- **No matching file** means the scanner couldn't identify an installation.
