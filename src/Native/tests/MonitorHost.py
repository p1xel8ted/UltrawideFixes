"""Exercise a generated starter on a private desktop without installing a fix."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).parent))
import Logging


def check(root, bits):
    Logging.build(root, bits)
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer"
    vs = subprocess.check_output([installer / "vswhere.exe", "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    setup = Path(vs) / f"VC/Auxiliary/Build/vcvars{bits}.bat"
    source = Path(__file__).with_suffix(".cpp")
    subprocess.run(["cmd.exe", "/d", "/c", "call", setup, ">nul", "&&", "cl", "/nologo", "/EHsc",
                    "/UNDEBUG", f"/DEXPECT_BITS={bits}", source, "user32.lib"], cwd=root, check=True,
                   env={**os.environ, "PATH": str(installer) + os.pathsep + os.environ["PATH"]})
    try:
        subprocess.run([root / "MonitorHost.exe"], cwd=root, check=True, timeout=40)
    finally:
        for path in (root / "MonitorHost.txt", root / "Scratch/bin/Scratch.Ultrawide.log"):
            if path.exists():
                print(path.read_text(), flush=True)
    print(f"Automatic monitor checks passed ({bits}-bit)", flush=True)


if __name__ == "__main__":
    for arch in (32, 64):
        with tempfile.TemporaryDirectory(prefix="native monitor ") as temp:
            check(Path(temp), arch)
