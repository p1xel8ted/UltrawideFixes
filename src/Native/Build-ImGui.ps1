# Dear ImGui v1.93.1, MIT. Only the build machine needs the pinned source archive.
[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('x64','x86')][string]$Arch)
$ErrorActionPreference = 'Stop'
$revision = '1ddd7ee13d12cf2663ca175141e38398fab39711'
$sha256 = '899AD58F468C6A931220EB14F325D8FB09E4BDBF3A001AFA76855523D1B0DC4E'
$root = Join-Path $env:LOCALAPPDATA 'UltrawideFixes\ImGui'
$key = (Get-FileHash -LiteralPath $PSCommandPath).Hash.Substring(0,16)
$build = "$root\$key\$Arch"
$archive = "$root\$revision.zip"
$headers = 'imgui.h','imconfig.h','imgui_internal.h','imstb_rectpack.h','imstb_textedit.h','imstb_truetype.h',
    'backends/imgui_impl_dx11.h','backends/imgui_impl_win32.h'
$sources = 'imgui.cpp','imgui_draw.cpp','imgui_widgets.cpp','imgui_tables.cpp',
    'backends/imgui_impl_dx11.cpp','backends/imgui_impl_win32.cpp'

function Build-ImGuiLibrary {
    New-Item -ItemType Directory -Force -Path "$build\Licenses","$build\include\backends" | Out-Null
    if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash -LiteralPath $archive).Hash -ne $sha256) {
        Invoke-WebRequest "https://codeload.github.com/ocornut/imgui/zip/$revision" -OutFile "$archive.tmp"
        if ((Get-FileHash -LiteralPath "$archive.tmp").Hash -ne $sha256) { throw 'Dear ImGui source hash mismatch.' }
        Move-Item -LiteralPath "$archive.tmp" -Destination $archive -Force
    }

    $installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
    $vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Install Visual Studio C++ x86/x64 build tools.' }
    $bits = if ($Arch -eq 'x86') { 32 } else { 64 }
    $setup = '"{0}\VC\Auxiliary\Build\vcvars{1}.bat" >nul' -f $vs,$bits
    # Keep the compiler's working path short even inside a long user profile.
    $work = New-Item -ItemType Directory -Path "$env:TEMP\imgui-$([guid]::NewGuid())"
    $oldPath = $env:Path
    Push-Location -LiteralPath $work.FullName
    try {
        [IO.Compression.ZipFile]::ExtractToDirectory($archive, $work.FullName)
        Set-Location -LiteralPath "$work\imgui-$revision"
        $env:Path = "$installer;$oldPath"
        $flags = '/nologo /c /O2 /MT /EHsc /MP /DNDEBUG /DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD /DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS /I.'
        cmd.exe /d /c "$setup && cl $flags $sources && lib /nologo /OUT:imgui.lib *.obj" | Out-Host
        if ($LASTEXITCODE) { throw "Dear ImGui $Arch compilation failed." }
        foreach ($file in $headers) { Copy-Item -LiteralPath $file -Destination "$build\include\$file" }
        Copy-Item -LiteralPath LICENSE.txt -Destination "$build\Licenses\ImGui.txt"
        Move-Item -LiteralPath imgui.lib -Destination "$build\imgui.lib" -Force
    } finally {
        $env:Path = $oldPath
        Pop-Location
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}

$mutex = [Threading.Mutex]::new($false, 'Local\NativeImGui')
try {
    try { $null = $mutex.WaitOne() } catch [Threading.AbandonedMutexException] {}
    try {
        $outputs = @('imgui.lib','Licenses\ImGui.txt') + @($headers | ForEach-Object { "include\$_" })
        foreach ($output in $outputs) {
            $file = [IO.FileInfo]::new("$build\$output")
            if (!$file.Exists -or !$file.Length) {
                Build-ImGuiLibrary
                break
            }
        }
    } finally { $mutex.ReleaseMutex() }
} finally { $mutex.Dispose() }

$flags = '/I"{0}\include" "{0}\imgui.lib" user32.lib gdi32.lib d3d11.lib dxgi.lib' -f $build
[pscustomobject]@{ ClArgs = $flags; Include = "$build\include"; Licenses = "$build\Licenses" }
