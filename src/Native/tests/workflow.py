"""Scratch-only native creation, update, dependency and optional archive checks."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

SRC = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(SRC / "Native/Unreal"))
from test_slot import Fixture


def run(*args, fails=False, cwd=None, timeout=None, env=None):
    result = subprocess.run(args, cwd=cwd, timeout=timeout, env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    assert bool(result.returncode) == fails, args
    return result.stdout


def package(script, project, asi, mid):
    plan = project.parent / "plan.json"
    archive = project.parent / "Scratch_0.1.0.zip"
    ini = project / asi.with_suffix(".ini").name
    files = {asi.name: str(asi), ini.name: str(ini)}
    plan.write_text(json.dumps(dict(version="0.1.0", arch="x64", project=str(project),
                                    files=files, fixes=[asi.name])))
    command = [sys.executable, "-I", script, plan, archive]
    run(*command)
    run(*command, "--check")
    with zipfile.ZipFile(archive) as z:
        names = ["MinHook", "ImGui"] + (["SafetyHook", "Zydis", "Zycore"] if mid else [])
        assert {f.filename for f in z.infolist() if not f.is_dir()} == {
            asi.name, ini.name, *(f"Licenses/{name}.txt" for name in names)
        }
        assert z.read(ini.name) == ini.read_bytes()
        for name in names:
            path = f"Licenses/{name}.txt"
            assert z.read(path) == (asi.parent / path).read_bytes()
    missing = "Zydis.txt" if mid else "ImGui.txt"
    (asi.parent / "Licenses" / missing).unlink()
    assert missing in run(*command, "--check", fails=True)


def guarded_mvci(root):
    # Only MVCI has this guard. The empty starter has its own disabled-state check.
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer"
    vs = run(installer / "vswhere.exe", "-latest", "-products", "*", "-requires",
             "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath")
    setup = Path(vs.strip()) / "VC/Auxiliary/Build/vcvars64.bat"
    mh = SRC / "MVCI/minhook/src"
    sources = [SRC / "Native/tests/MVCIHost.cpp", mh / "buffer.c", mh / "hook.c",
               mh / "trampoline.c", mh / "hde/hde64.c"]
    run("cmd.exe", "/d", "/c", "call", setup, "&&", "cl", "/nologo", "/EHsc",
        *sources, "/FeHost.exe", "user32.lib", "version.lib", cwd=root,
        env={**os.environ, "PATH": str(installer) + os.pathsep + os.environ["PATH"]})
    for case, path, evidence, allowed, installs in (
        ("accepted", "Binaries/Win64/MVCI.exe", 1, 1, 1),
        ("launcher", "MVCI.exe", 1, 0, 0),
        ("renamed", "Binaries/Win64/Other.exe", 1, 0, 0),
        ("missing", "Binaries/Win64/MVCI.exe", 0, 1, 0),
    ):
        exe = root / case / path
        exe.parent.mkdir(parents=True)
        shutil.copyfile(root / "Host.exe", exe)
        print(f"MVCI host {case}", flush=True)
        output = run(exe, case, cwd=exe.parent, timeout=10)
        expected = (f"completed evidence={evidence} allowed={allowed} "
                    f"installed={installs} count={installs}")
        if output.splitlines() != ["started", expected]:
            raise AssertionError(f"{case} expected startup and {expected}")
        if case == "missing":
            diagnostic = (exe.parent / "preflight.log").read_text()
            print(diagnostic, flush=True)
            assert 'host fixture skipped: "fixture" unavailable' in diagnostic


def checked_build(project, bits):
    output = run("pwsh", "-NoProfile", "-File", project / "build.ps1")
    for check in ("Native settings", "Native loader checks", "Native call destination checks", "Native graphics diagnostics",
                  "Native viewport restoration", "Native menu resize", "Native log recovery"):
        assert output.count(f"{check} passed") == 1, check
        assert f"{check} passed ({bits}-bit)" in output, check
    return output


def check_settings(project, bits, cases=(("548", "0", "1", "test"),)):
    native = project.parent / "Native"
    with tempfile.TemporaryDirectory(prefix="settings window ") as tmp:
        folder = Path(tmp)
        run(sys.executable, "-I", "-B", native / "Config/schema.py", project, folder / "GameSettings.inc")
        arch = "x86" if bits == 32 else "x64"
        run("pwsh", "-NoProfile", "-Command", """
            $ErrorActionPreference = 'Stop'
            $installer = "${env:ProgramFiles(x86)}\\Microsoft Visual Studio\\Installer"
            $vs = & "$installer\\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
            $env:Path = "$installer;$env:Path"
            $lib = & "$env:NATIVE_ROOT/Build-ImGui.ps1" -Arch $env:TEST_ARCH
            $setup = '"{0}\\VC\\Auxiliary\\Build\\vcvars{1}.bat" >nul' -f $vs,$env:TEST_BITS
            $cc = 'cl /nologo /std:c++17 /utf-8 /MT /EHsc /UNDEBUG /I. "{0}\\tests\\SettingsWindow.cpp" {1}' -f $env:NATIVE_ROOT,$lib.ClArgs
            cmd.exe /d /c "$setup && $cc"
            exit $LASTEXITCODE
        """, cwd=folder, env={**os.environ, "NATIVE_ROOT": str(native), "TEST_ARCH": arch, "TEST_BITS": str(bits)})
        for case in cases:
            shutil.copyfile(project / f"{project.name}.Ultrawide.ini", folder / "preview.ini")
            run(folder / "SettingsWindow.exe", "window.bmp", *case, cwd=folder, timeout=30)


def exercise(fixture, packager):
    run(sys.executable, "-I", "-B", SRC / "Native/tests/test_config_schema.py")
    run(sys.executable, "-I", "-B", SRC / "Native/tests/MonitorHost.py")
    check_settings(SRC / "MVCI", 64, (("1920", "1080", "1", "mvci"), ("1280", "720", "1.5", "mvci")))
    check_settings(SRC / "MarvelsMidnightSuns", 64, (("5120", "1440", "2", "layouts"),
                                                  ("3200", "600", "1.25", "layouts")))
    check_settings(SRC / "LiveALive", 64, (("3440", "1440", "1", "layouts"),
                                          ("3200", "600", "1.25", "layouts")))
    guarded_mvci(fixture.base)
    root = fixture.base / "scratch src"
    for folder in ("Native", "_Template", "Shared", "MVCI/minhook"):
        shutil.copytree(SRC / folder, root / folder, ignore=shutil.ignore_patterns("bin", "__pycache__"))
    shutil.copy(SRC / "zip.target", root)
    shutil.copy(SRC / "Invoke-UnityChecks.ps1", root)
    create = ["pwsh", "-NoProfile", "-File", shutil.copy(SRC / "new-fix.ps1", root)]
    for kind in ("Mono", "IL2CPP"):
        (root / "Sample_Data").mkdir(exist_ok=True)
        if kind == "IL2CPP":
            (root / "GameAssembly.dll").touch()
        run(*create, "-Name", kind, "-Title", kind, "-GamePath", root)
        props = (root / kind / kind / "Environment.props").read_text()
        assert ("InteropPath" if kind == "IL2CPP" else "ManagedPath") in props
        assert f"{kind}.csproj" in (root / kind / f"{kind}.sln").read_text()

    run(*create, "-Name", "Scratch32", "-Native", "x86")
    checked_build(root / "Scratch32", 32)
    check_settings(root / "Scratch32", 32)
    run(*create, "-Name", "Scratch", "-Native", "x64")
    project = root / "Scratch"
    build = ["pwsh", "-NoProfile", "-File", project / "build.ps1"]
    asi = project / "bin/Scratch.Ultrawide.asi"
    record = asi.with_suffix(".asi.build.json")
    notice = asi.parent / "Licenses/SafetyHook.txt"
    manifest = project / "UnrealSlot.json"
    manifest.write_text("invalid")
    game = project / "Game.h"
    original = game.read_text()
    game.write_text(original + '\n#if 0\n#include <NativeMidHook.h>\n#include <UnrealSlot.h>\n#endif\n')
    log = checked_build(project, 64)
    check_settings(project, 64)
    assert json.loads(record.read_text()) == dict(sha256=hashlib.sha256(asi.read_bytes()).hexdigest(),
                                                  arch="x64", midHook=False, imgui=True)
    assert asi.is_file() and not notice.exists() and "UMG slot" not in log and "migration" not in log
    if packager:
        package(packager, project, asi, False)
    run(sys.executable, "-I", "-c", """
import ctypes, _ctypes, sys, time
from pathlib import Path
module = ctypes.WinDLL(sys.argv[1])
log = Path(sys.argv[1]).with_suffix('.log')
for _ in range(100):
    if log.exists() and b'No verified targets' in log.read_bytes() and b'Ultrawide settings: F5' in log.read_bytes():
        break
    time.sleep(.05)
else:
    raise AssertionError('starter did not report disabled state')
time.sleep(.7)
kernel = ctypes.windll.kernel32
assert not kernel.GetModuleHandleW("d3d11.dll") and not kernel.GetModuleHandleW("d3dcompiler_47.dll")
_ctypes.FreeLibrary(module._handle)
for _ in range(40):
    if not kernel.GetModuleHandleW(Path(sys.argv[1]).name):
        break
    time.sleep(.05)
else:
    raise AssertionError("settings kept unloaded starter resident")
print("F5 registered, graphics delayed, active timer unloaded")
""", asi, timeout=20)
    # A failed recovery check must leave no previous build available for packaging.
    logging_test = root / "Native/tests/Logging.py"
    original_test = logging_test.read_bytes()
    logging_test.write_text("raise SystemExit('simulated log recovery failure')\n")
    failure = run(*build, fails=True)
    assert "simulated log recovery failure" in failure and "Native log recovery checks failed" in failure
    assert not asi.exists() and not record.exists()
    logging_test.write_bytes(original_test)

    # Preprocessing should catch a disabled call even when the shared include is present.
    source = project / "dllmain.cpp"
    startup = source.read_bytes()
    for call, explanation in ((b"monitor.start(", "needs a window monitor"),
                              (b"monitor.stop(", "stop the window monitor"),
                              (b"LogWhatIsLoaded(", "needs a graphics library snapshot"),
                              (b"StartLog(", "needs StartLog")):
        assert call in startup
        source.write_bytes(startup.replace(call, b"disabled("))
        assert explanation in run(*build, fails=True)
        assert not asi.exists() and not record.exists()
    source.write_bytes(startup)

    game.write_text(original + '\n#include "Widget.hpp"\n')
    widget = project / "Widget.hpp"
    widget.write_text("""
#include <UnrealSlot.h>
#include <NativeMidHook.h>
static void Adjust(safetyhook::Context&) {}
extern "C" __declspec(dllexport) bool TryInstall(Target& target) {
    static NativeMidHook owner;
    static UnrealSlot::Reader reader;
    NativeMidChange adjust{owner, target, 0, Adjust};
    bool bound = reader.bind(target, [](BYTE*, const char*, const char*) { return false; }, Log);
    return InstallFeature("Fixture", {Require("widget", bound), adjust.Change()});
}
""")
    shutil.copyfile(fixture.manifest, manifest)
    assert "UMG slot compiled" in run(*build) and notice.is_file()
    assert json.loads(record.read_text())["midHook"] is True
    if packager:
        package(packager, project, asi, True)
    fixture.exe.write_bytes(fixture.exe.read_bytes() + b"changed")
    assert "UMG slot disabled" in run(*build) and asi.exists()
    manifest.unlink()
    widget.write_text("#include <UnrealSlot.h>\n#ifdef UNREAL_SLOT_READY\n#error stale SDK\n#endif\n")
    assert "UMG slot disabled" in run(*build) and not notice.exists()
    shadow = project / "UnrealSlot.h"
    widget.write_text("#include <UnrealSlot.h>\n")
    shadow.write_text("#define UNREAL_SLOT_READY\n")
    assert "stale UnrealSlot.h" in run(*build, fails=True) and not asi.exists()
    shadow.unlink()
    widget.write_text("#include <NativeMidHook.h>\n")
    (root / "Native/Build-MidHook.ps1").write_text("throw 'missing dependency fixture'")
    assert "missing dependency fixture" in run(*build, fails=True) and not asi.exists()
    assert not record.exists()
    game.write_text(original)
    with (project / "Scratch.Ultrawide.ini").open("a") as ini:
        ini.write("\n[Display]\n; @label Status display width\n; @help Auto uses the full window. A narrower ratio brings the gauges closer together.\nHUDAspect=16:9\n")
    updated = checked_build(project, 64)
    assert "UMG slot" not in updated and asi.exists() and not notice.exists()
    assert "2 controls, F5" in updated
    graphics = root / "Native/tests/Graphics.cpp"
    graphics.write_text('#include <cstdio>\nint main() { puts("simulated graphics failure"); return 1; }\n')
    failure = run(*build, fails=True)
    assert "simulated graphics failure" in failure and "checks or compilation failed" in failure
    assert not asi.exists() and not record.exists()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--packager", type=Path)
    case = Fixture()
    try:
        case.setUp()
        exercise(case, parser.parse_args().packager)
        print("Native workflow passed")
    finally:
        case.doCleanups()
