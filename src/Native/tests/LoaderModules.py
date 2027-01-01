"""Exercise the real startup snapshot in isolated processes with disposable DLLs."""
import argparse
import hashlib
import os
import re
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
    (root / "Proxy.cpp").write_text("""
extern "C" __declspec(dllexport) void ReShadeRegisterAddon() {}
extern "C" __declspec(dllexport) void ReShadeUnregisterAddon() {}
""")
    (root / "Special.cpp").write_text("""
extern "C" __declspec(dllexport) void SK_GetDLLRole() {}
extern "C" __declspec(dllexport) void SK_GetCommandProcessor() {}
""")
    (root / "Renamed.rc").write_text(r"""
1 VERSIONINFO
FILEVERSION 7,8,9,10
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "040904b0"
        BEGIN
            VALUE "ProductName", "DXVK\0"
            VALUE "FileVersion", "7.8.9.10\0"
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x0409, 1200
    END
END
""")
    host = Path(__file__).with_name("LoaderHost.cpp")
    compiler = ["cl", "/nologo", "/O2", "/MT", "/EHsc"]
    subprocess.run(["cmd.exe", "/d", "/c", "call", setup, ">nul", "&&",
                    *compiler, "/LD", "Empty.cpp", "&&",
                    "rc", "/nologo", "Renamed.rc", "&&",
                    *compiler, "/LD", "Empty.cpp", "Renamed.res", "/FeRenamed.dll", "&&",
                    *compiler, "/LD", "Proxy.cpp", "&&",
                    *compiler, "/LD", "Special.cpp", "&&",
                    *compiler, f"/DEXPECT_BITS={bits}", host, "user32.lib", "version.lib"],
                   cwd=root, check=True, env={**os.environ, "PATH": str(installer) + os.pathsep + os.environ["PATH"]})


def check(root, bits):
    build(root, bits)
    shutil.copyfile(root / "Empty.dll", root / "Empty.asi")
    shutil.copyfile(root / "Empty.dll", root / "Other.asi")
    unicode_name = "\u65e5\u672c.dll"
    (root / unicode_name).write_bytes(b"abc" * 100000)
    other = root / "other"
    other.mkdir()
    steam = "steam_api64.dll" if bits == 64 else "steam_api.dll"
    for name in (*ADDED, steam, "d3d9.dll", "d3d11.dll"):
        for folder in (root, other):
            shutil.copyfile(root / "Empty.dll", folder / name)
    for names in ((), ("d3d11.dll",), ("d3d9.dll", "d3d11.dll", "opengl32.dll")):
        subprocess.run([root / "LoaderHost.exe", steam, "adjacent", *names], cwd=root,
                       check=True, timeout=15)
        snapshot = (root / "Empty.log").read_text(encoding="utf-8")
        lines = [line.partition("] ")[2] for line in snapshot.splitlines() if line.startswith("[")]
        expected = [f"Loader: {name}" for name in names]
        expected.extend(["Window opened", "Steam: yes. Graphics libraries loaded: " + (", ".join(names) or "none"),
                         "Mod loaded: Other.asi", "Mod loaded: Empty.asi"])
        hashes = [line for line in lines if line.startswith("SHA-256 ")]
        wanted = [f"SHA-256 {name}: {hashlib.sha256((root / name).read_bytes()).hexdigest()}"
                  for name in ("LoaderHost.exe", "Empty.asi", "Other.asi", steam, unicode_name, *names)]
        wanted.append("SHA-256 Missing.dll: unavailable")
        if sorted(hashes) != sorted(wanted):
            raise AssertionError(f"{bits}-bit unexpected hashes: {snapshot}")
        if [line for line in lines if not line.startswith(("SHA-256 ", "File: "))] != expected:
            raise AssertionError(f"{bits}-bit unexpected snapshot: {snapshot}")
        print(f"{bits}-bit hashes verified for {names}")

        for name in ("LoaderHost.exe", "Empty.asi", *names):
            if f"File: {name} | location=game | product=" not in snapshot or " | version=" not in snapshot:
                raise AssertionError(snapshot)
    reno = f"ReNoDX-test.ADDON{bits}"
    special = f"SpecialK{bits}.dll"
    shutil.copyfile(root / "Special.dll", root / "d3d11.dll")
    shutil.copyfile(root / "Special.dll", root / special)
    rules = (Path(__file__).parents[1] / "ModuleRules.inc").read_text()
    fixtures = {name: label for name, label in re.findall(r'\{"name", "([^"]+)", "([^"]+)"', rules)
                if label not in ("Graphics library", "Steam API", "Steam overlay")}
    fixtures.update({"FlawlessWidescreen.dll": "Flawless Widescreen", "LosslessScaling.dll": "Lossless Scaling",
                     "OtherUltrawideFix.asi": "Ultrawide fix"})
    for name in (*fixtures, "GameOverlayRenderer64.dll", "SpecialK.dll", reno, "Late.addon", "Unused.addon", "ReShade64.dll", "Unrelated.dll"):
        shutil.copyfile(root / "Empty.dll", root / name)
    fixtures["Renamed.dll"] = "DXVK"
    shutil.copyfile(root / "Proxy.dll", root / "dxgi.dll")
    subprocess.run([root / "LoaderHost.exe", "dxgi.dll", "graphics-mods", special, "d3d11.dll",
                    "SpecialK.dll", reno, "ReShade64.dll", "Unrelated.dll", *fixtures],
                   cwd=root, check=True, timeout=25)
    snapshot = (root / "Empty.log").read_text(encoding="utf-8")
    lines = [line.partition("] ")[2] for line in snapshot.splitlines() if line.startswith("[")]
    if "File: Renamed.dll | location=game | product=DXVK | version=7.8.9.10" not in snapshot:
        raise AssertionError(snapshot)
    sections = re.split(r"^=== (.+) ===$", snapshot, flags=re.MULTILINE)
    assert sections[1::2][:7] == ["Startup", "Detected tools and mods", "File details and SHA-256",
                                  "New modules", "File details and SHA-256", "New modules", "File details and SHA-256"], snapshot
    assert "ReShade loaded:" in sections[4] and "Late.addon" in sections[8] and "GameOverlayRenderer64.dll" in sections[12]
    for block in (sections[6], sections[10], sections[14]):
        rows = [line.partition("] ")[2] for line in block.strip().splitlines()]
        assert rows and len(rows) % 2 == 0
        for info, digest in zip(rows[::2], rows[1::2]):
            assert info.startswith("File: ") and digest.startswith("SHA-256 " + info[6:].split(" | ")[0] + ": "), block
    fixtures["GameOverlayRenderer64.dll"] = "Steam overlay"
    for name, label in fixtures.items():
        if lines.count(f"Module match ({label}): {name}") != 1 or snapshot.count(f"SHA-256 {name}:") != 1:
            raise AssertionError(f"{name} / {label}: {snapshot}")
    for label, name in (("ReShade loaded", "dxgi.dll"), ("RenoDX loaded (filename)", reno),
                        ("Special K loaded", special), ("Special K loaded", "d3d11.dll"),
                        ("Possible Special K (filename)", "SpecialK.dll"),
                        ("Possible ReShade (filename)", "ReShade64.dll"),
                        ("ReShade add-on loaded (extension)", "Late.addon")):
        digest = hashlib.sha256((root / name).read_bytes()).hexdigest()
        if lines.count(f"{label}: {name}") != 1 or lines.count(f"SHA-256 {name}: {digest}") != 1:
            raise AssertionError(snapshot)
    if any(value in snapshot for value in ("Unused.addon", "Unrelated.dll", "\\", "/")):
        raise AssertionError(snapshot)
    print(f"{bits}-bit renamed proxies, Special K, RenoDX, add-on and late load checks passed")

    for name in ADDED:
        for mode in ("unloaded", "other", "system", "adjacent"):
            result = subprocess.run([root / "LoaderHost.exe", name, mode], cwd=root,
                                    capture_output=True, text=True, timeout=15)
            if result.returncode == 10 and mode == "system":
                print(f"{bits}-bit {name} system copy unavailable")
                continue
            if result.returncode:
                raise RuntimeError(f"{bits}-bit {name} {mode} host failed ({result.returncode})")
            snapshot = (root / "Empty.log").read_text(encoding="utf-8")
            lines = [line.partition("] ")[2] for line in snapshot.splitlines() if line.startswith("[")]
            loaders = [line for line in lines if line.startswith("Loader:")]
            expected = [f"Loader: {name}"] if mode == "adjacent" else []
            graphics = [line for line in lines if line.startswith("Steam:")]
            if (len(graphics) != 1 or not graphics[0].startswith("Steam: no. Graphics libraries loaded: ") or
                    loaders != expected or
                    (expected and expected[0] not in snapshot.partition("Window opened")[0])):
                raise AssertionError(f"{bits}-bit {name} {mode} unexpected snapshot")
            if any(c in snapshot for c in "\\/"):
                raise AssertionError("Path in startup log")
            print(f"{bits}-bit {name} {mode} -> {loaders}")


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
