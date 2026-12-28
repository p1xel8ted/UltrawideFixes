"""Scratch-only native creation, update, dependency and optional archive checks."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

SRC = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(SRC / "Native/Unreal"))
from test_slot import Fixture


def run(*args, fails=False):
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    assert bool(result.returncode) == fails, args
    return result.stdout


def package(script, project, asi, mid):
    plan = project.parent / "plan.json"
    archive = project.parent / "Scratch_0.1.0.zip"
    files = {asi.name: str(asi)}
    plan.write_text(json.dumps(dict(version="0.1.0", arch="x64", project=str(project),
                                    files=files, fixes=[asi.name])))
    command = [sys.executable, "-I", script, plan, archive]
    run(*command)
    run(*command, "--check")
    with zipfile.ZipFile(archive) as z:
        names = ["MinHook"] + (["SafetyHook", "Zydis", "Zycore"] if mid else [])
        assert {f.filename for f in z.infolist() if not f.is_dir()} == {
            asi.name, *(f"Licenses/{name}.txt" for name in names)
        }
        for name in names:
            path = f"Licenses/{name}.txt"
            assert z.read(path) == (asi.parent / path).read_bytes()
    missing = "Zydis.txt" if mid else "MinHook.txt"
    (asi.parent / "Licenses" / missing).unlink()
    assert missing in run(*command, "--check", fails=True)


def exercise(fixture, packager):
    root = fixture.base / "scratch src"
    for folder in ("Native", "_Template", "MVCI/minhook"):
        shutil.copytree(SRC / folder, root / folder, ignore=shutil.ignore_patterns("bin", "__pycache__"))
    shutil.copy(SRC / "zip.target", root)
    create = ["pwsh", "-NoProfile", "-File", shutil.copy(SRC / "new-fix.ps1", root)]
    for kind in ("Mono", "IL2CPP"):
        (root / "Sample_Data").mkdir(exist_ok=True)
        if kind == "IL2CPP":
            (root / "GameAssembly.dll").touch()
        run(*create, "-Name", kind, "-Title", kind, "-GamePath", root)
        props = (root / kind / kind / "Environment.props").read_text()
        assert ("InteropPath" if kind == "IL2CPP" else "ManagedPath") in props
        assert f"{kind}.csproj" in (root / kind / f"{kind}.sln").read_text()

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
    log = run(*build)
    assert json.loads(record.read_text()) == dict(sha256=hashlib.sha256(asi.read_bytes()).hexdigest(),
                                                  arch="x64", midHook=False)
    assert asi.is_file() and not notice.exists() and "UMG slot" not in log and "migration" not in log
    if packager:
        package(packager, project, asi, False)
    run(sys.executable, "-I", "-c", """
import ctypes, sys, time
from pathlib import Path
module = ctypes.WinDLL(sys.argv[1])
log = Path(sys.argv[1]).with_suffix('.log')
for _ in range(100):
    if log.exists() and b'No verified targets' in log.read_bytes():
        break
    time.sleep(.05)
else:
    raise AssertionError('starter did not report disabled state')
""", asi)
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
    assert "UMG slot" not in run(*build) and asi.exists() and not notice.exists()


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
