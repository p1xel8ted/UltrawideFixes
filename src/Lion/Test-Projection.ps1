$ErrorActionPreference = 'Stop'
$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vs = & "$installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio C++ x86/x64 build tools.' }

$work = New-Item -ItemType Directory -Path (Join-Path $env:TEMP "LionTests-$([guid]::NewGuid())")
$oldPath = $env:Path
try {
    $env:Path = "$installer;$oldPath"
    $setup = '"{0}\VC\Auxiliary\Build\vcvars64.bat" >nul' -f $vs
    $compile = 'cl /nologo /O2 /MT /EHsc /W4 "{0}\tests.cpp" /Fo"{1}\tests.obj" /Fe"{1}\tests.exe"' -f $PSScriptRoot,$work.FullName
    $settings = 'cl /nologo /O2 /MT /EHsc /W4 /wd4505 "{0}\SettingsTests.cpp" /Fo"{1}\settings.obj" /Fe"{1}\settings.exe"' -f $PSScriptRoot,$work.FullName
    $motion = 'cl /nologo /O2 /MT /EHsc /W4 /wd4505 "{0}\MotionTests.cpp" /Fo"{1}\motion.obj" /Fe"{1}\motion.exe"' -f $PSScriptRoot,$work.FullName
    python -B "$PSScriptRoot\..\Native\Unreal\build.py" "$PSScriptRoot\UnrealSlot.json" $work.FullName
    if ($LASTEXITCODE) { throw 'Could not build the slot reader.' }
    $scene = 'cl /nologo /O2 /MT /EHsc /W4 /wd4505 /wd4324 /I"{0}\..\Native" /I"{1}" "{0}\SceneTests.cpp" /Fo"{1}\scene.obj" /Fe"{1}\scene.exe"' -f $PSScriptRoot,$work.FullName
    cmd.exe /d /c "$setup && $compile && $settings && $motion && $scene"
    if ($LASTEXITCODE) { throw 'Could not build Lion projection tests.' }
    & "$work\tests.exe"
    if ($LASTEXITCODE) { throw 'Lion projection tests failed.' }
    & "$work\settings.exe" "$PSScriptRoot\Lion.Ultrawide.ini"
    if ($LASTEXITCODE) { throw 'Lion settings tests failed.' }
    & "$work\motion.exe" "$PSScriptRoot\Lion.Ultrawide.ini"
    if ($LASTEXITCODE) { throw 'Lion motion tests failed.' }
    & "$work\scene.exe"
    if ($LASTEXITCODE) { throw 'Lion scene tests failed.' }
} finally {
    $env:Path = $oldPath
    if ($work.Parent.FullName -eq (Resolve-Path -LiteralPath $env:TEMP).Path) {
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}
