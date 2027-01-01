#requires -Version 7.2
$ErrorActionPreference = 'Stop'
$root = Join-Path ([IO.Path]::GetTempPath()) ("uw-projects-" + [guid]::NewGuid())
$folder = Join-Path $root 'steamapps/common/Test/BepInEx/plugins'
$registry = Join-Path $root 'registry.json'
$scanner = Join-Path $PSScriptRoot 'Get-InstalledProjects.ps1'
function Test-InventoryState([string]$Expected,[string]$Version='1.0') {
    @{schemaVersion=1;projects=@{demo=@{game='Test';name='Example';steam=123;kind='mod'
        status='listed';loader='BepInEx 5';pages=@('example')}}
        pages=@{example=@{version=$Version}}} | ConvertTo-Json -Depth 6 | Set-Content $registry
    $rows = @(& $scanner -Library @($root,$root) -RegistryFile $registry)
    if ($rows.Count -ne 1 -or $rows[0].Status -ne $Expected) { throw "Expected $Expected, got $($rows.Status)" }
}
try {
    [void][IO.Directory]::CreateDirectory($folder)
    '"appid" "123" "installdir" "Test"' | Set-Content "$root/steamapps/appmanifest_123.acf"
    Test-InventoryState 'No matching file'
    $source = (Get-Process -Id $PID).Path
    $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($source)
    $number = '{0}.{1}.{2}.{3}' -f $version.FileMajorPart,$version.FileMinorPart,$version.FileBuildPart,$version.FilePrivatePart
    Copy-Item -LiteralPath $source -Destination "$folder/Example.dll"
    Test-InventoryState 'Newer' '0.0'
    Test-InventoryState 'Current' $number
    Test-InventoryState 'Older' '9999.0'
    Test-InventoryState 'Unknown version' '1.0-beta'
    Copy-Item -LiteralPath $source -Destination "$folder/Example (Steam).dll"
    Test-InventoryState 'Multiple matches'
    '"appid" "123" "installdir" ".."' | Set-Content "$root/steamapps/appmanifest_123.acf"
    if (& $scanner -Library $root -RegistryFile $registry) { throw 'Accepted invalid Steam path' }
    Write-Output 'Installed project checks passed.'
} finally {
    $temp = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\','/')
    if ((Split-Path $root) -eq $temp -and (Split-Path $root -Leaf) -match '^uw-projects-[0-9a-f-]{36}$') {
        Remove-Item -LiteralPath $root -Recurse -Force
    }
}
