"""Compile and restart a profile reader under ASCII and non-ANSI Windows paths."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import time


def main():
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    os.environ["PATH"] = str(installer.parent) + os.pathsep + os.environ["PATH"]
    vs = subprocess.check_output([installer, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    source = Path(__file__).resolve().with_suffix(".cpp")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for bits in (32, 64):
            setup = Path(vs) / f"VC/Auxiliary/Build/vcvars{bits}.bat"
            subprocess.run(f'"{setup}" >nul && cl /nologo /EHsc /W4 /WX "{source}"',
                           cwd=root, shell=True, check=True)
            for name in ("ASCII", "日本語-🌐"):
                folder = root / f"{bits}-{name}"
                folder.mkdir()
                exe = folder / "9thDawnII.Ultrawide.exe"
                shutil.copyfile(root / "ProfilePaths.exe", exe)
                subprocess.run([exe], check=True)
                roundtrip = str(exe).encode("mbcs", "replace").decode("mbcs")
                args = [exe, str(int(roundtrip == str(exe)))]
                if bits == 32:
                    asi = exe.with_suffix(".asi")
                    shutil.copyfile(source.parents[2] / "9thDawnII/bin" / asi.name, asi)
                    args.append("load")
                subprocess.run(args, check=True, timeout=15)
                if bits == 32:
                    log = exe.with_suffix(".log").read_text(encoding="utf-8-sig", errors="replace")
                    startup = next(line for line in log.splitlines() if "At launch Enabled=" in line)
                    if "NativeScale=1," not in startup:
                        raise RuntimeError(startup)
                    print(startup)
                else:
                    host = folder / "MZZXLC.exe"
                    shutil.copyfile(exe, host)
                    asi = folder / "MegaManZeroZX.Ultrawide.asi"
                    shutil.copyfile(source.parents[2] / "MegaManZeroZX/bin" / asi.name, asi)
                    asi.with_suffix(".ini").write_text("[Display]\nZeroView=Full\n[Internal]\nNativeResolutionSet=1\n")
                    subprocess.run([host, "mega"], cwd=folder, check=True, timeout=15)
                    log = asi.with_suffix(".log").read_text(encoding="utf-8-sig", errors="replace")
                    startup = next(line for line in log.splitlines() if "Settings: Zero view" in line)
                    if "Zero view Full" not in startup or "already set" not in startup:
                        raise RuntimeError(startup)
                    print(startup)
                if name != "ASCII" and roundtrip == str(exe):
                    print("Active code page represents Unicode. ANSI negative control unavailable.")
        # Compiler helper processes can briefly retain the build directory.
        time.sleep(1)


if __name__ == "__main__":
    main()
