"""Exercise the real startup snapshot in isolated processes with disposable DLLs."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).parent))
from test_loader_inventory import ADDED


def build(root, bits):
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer"
    vs = subprocess.check_output([installer / "vswhere.exe", "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    setup = Path(vs) / f"VC/Auxiliary/Build/vcvars{bits}.bat"
    (root / "Empty.cpp").write_text('extern "C" __declspec(dllexport) void Empty() {}')
    host = Path(__file__).with_name("LoaderHost.cpp")
    compiler = ["cl", "/nologo", "/O2", "/MT", "/EHsc"]
    subprocess.run(["cmd.exe", "/d", "/c", "call", setup, ">nul", "&&",
                    *compiler, "/LD", "Empty.cpp", "&&",
                    *compiler, f"/DEXPECT_BITS={bits}", host, "user32.lib", "version.lib"],
                   cwd=root, check=True, env={**os.environ, "PATH": str(installer) + os.pathsep + os.environ["PATH"]})


def check(root, bits):
    build(root, bits)
    shutil.copyfile(root / "Empty.dll", root / "Empty.asi")
    other = root / "other"
    other.mkdir()
    for name in ADDED:
        for folder in (root, other):
            shutil.copyfile(root / "Empty.dll", folder / name)
    for name in ADDED:
        for mode in ("unloaded", "other", "system", "adjacent"):
            result = subprocess.run([root / "LoaderHost.exe", name, mode], cwd=root,
                                    capture_output=True, text=True, timeout=15)
            if result.returncode == 10 and mode == "system":
                print(f"{bits}-bit {name} system copy unavailable")
                continue
            if result.returncode:
                raise RuntimeError(f"{bits}-bit {name} {mode} host failed ({result.returncode})")
            snapshot = (root / "Empty.log").read_text()
            lines = [line.partition("] ")[2] for line in snapshot.splitlines()]
            loaders = [line for line in lines if line.startswith("Loader:")]
            expected = [f"Loader: {name}"] if mode == "adjacent" else []
            if (not any(line.startswith("Steam:") for line in lines) or loaders != expected or
                    (expected and expected[0] not in snapshot.partition("Window opened")[0])):
                raise AssertionError(f"{bits}-bit {name} {mode} unexpected snapshot")
            if any(c in snapshot for c in "\\/"):
                raise AssertionError("Path in startup log")
            print(f"{bits}-bit {name} {mode} -> {loaders or 'no Loader line'}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--arch", choices=("x86", "x64"))
    arch = parser.parse_args().arch
    for architecture in (32, 64):
        if arch and arch != ("x86" if architecture == 32 else "x64"):
            continue
        with tempfile.TemporaryDirectory(prefix="private loader host ") as temp:
            check(Path(temp), architecture)
        print(f"Native loader checks passed ({architecture}-bit)")
