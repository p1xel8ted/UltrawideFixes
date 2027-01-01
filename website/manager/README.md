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

## Install, update and restore plugin files

Use Python 3.13 or later on Windows. Close the game first. Use the project
page's installation order and version checks to choose trusted files. Extract
each dependency and fix into its own staging folder outside the game, keeping
the relative paths used in the game directory.

From the repository root, substitute your actual folders for these examples.

```powershell
$game = 'D:\SteamLibrary\steamapps\common\Example'
$tool = 'website/manager/packages.py'
python $tool $game --backup
python $tool $game --install D:\Staging\Dependency D:\Staging\Fix
python $tool $game --install D:\Staging\Dependency D:\Staging\Fix --apply
python $tool $game --restore "$HOME\ModBackups\plugins-example"
```

Install and restore preview changes until you add `--apply`. Package folders
are processed in argument order. The tool rejects overlapping packages,
linked files and unsupported paths. It takes a verified local backup before
writing files and attempts to reverse completed writes if the batch fails.
Restore checks the saved hashes and installation path and leaves files added
after the backup in place. Use only backups you trust. Use `--backups` to
choose a different backup location. Keep backups outside game and staging folders.

Supported files include BepInEx plugin DLLs, JSON, CFG and INI files, BepInEx
configuration CFG files, MelonLoader DLLs directly under Mods, and root
`*.Ultrawide.asi` and `*.Ultrawide.ini` files. Full loader bundles, proxy DLLs,
game binaries and save files are outside the tool's scope. Install required
loaders separately. The tool does not download or resolve dependencies.

Run `python -m unittest discover -s website/manager` for temporary-folder tests.
