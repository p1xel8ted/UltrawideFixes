"""Build isolated loader entry points and exercise Windows diagnostics without a game install."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys
import tempfile

SRC = Path(__file__).resolve().parents[1] / "src"
sys.path.insert(0, str(SRC / "Native/tests"))
from LoaderModules import build


def check(root):
    build(root, 64)
    loader = root / "Loader"
    loader.mkdir()
    (loader / "MelonLoader.csproj").write_text("""<Project Sdk="Microsoft.NET.Sdk">
<PropertyGroup><TargetFramework>net8.0</TargetFramework></PropertyGroup></Project>""")
    (loader / "Loader.cs").write_text("""
public class Sink {
    public void Msg(string text) => System.Console.WriteLine(text);
    public void LogInfo(object text) => System.Console.WriteLine(text);
}
namespace MelonLoader { public class MelonMod { protected Sink LoggerInstance = new Sink(); } }
namespace BepInEx {
    public class BepInPlugin : System.Attribute {}
    public class BaseUnityPlugin { protected Sink Logger = new Sink(); }
    public class BasePlugin { protected Sink Log = new Sink(); }
}
""")
    host = root / "Host"
    host.mkdir()
    (host / "Host.csproj").write_text(f"""<Project Sdk="Microsoft.NET.Sdk">
<PropertyGroup><TargetFramework>net8.0</TargetFramework><OutputType>Exe</OutputType>
<Product>Test Game</Product><FileVersion>1.2.3.4</FileVersion></PropertyGroup>
<ItemGroup><ProjectReference Include="../Loader/MelonLoader.csproj" /></ItemGroup>
<Import Project="{SRC / 'Shared/HookChecks.targets'}" />
</Project>""")
    (host / "Plugin.cs").write_text("""
using System;
using System.Runtime.InteropServices;
using System.Threading;
[BepInEx.BepInPlugin] class Mono : BepInEx.BaseUnityPlugin { public void Awake() {} }
[BepInEx.BepInPlugin] class Interop : BepInEx.BasePlugin { public void Load() {} }
class Melon : MelonLoader.MelonMod { public void OnInitializeMelon() {} }
class Program {
    static void Main() {
        NativeLibrary.Load(System.IO.Path.GetFullPath("wrapper.dll"));
        NativeLibrary.Load(System.IO.Path.GetFullPath("Renamed.dll"));
        NativeLibrary.Load(System.IO.Path.GetFullPath("RenoDX-test.addon64"));
        NativeLibrary.Load(System.IO.Path.GetFullPath("Other/RTSSHooks64.dll"));
        NativeLibrary.Load(System.IO.Path.Combine(Environment.SystemDirectory, "dxgi.dll"));
        new Melon().OnInitializeMelon();
        new Mono().Awake();
        new Interop().Load();
        Thread.Sleep(3500);
        NativeLibrary.Load(System.IO.Path.GetFullPath("DiscordHook64.dll"));
        Thread.Sleep(8000);
    }
}
""")
    subprocess.run(["dotnet", "build", "-p:NuGetAudit=false"], cwd=host, check=True, timeout=90)
    generated = next((host / "obj").glob("**/HookChecks/*/Plugin.cs"))
    assert generated.read_text().count("UltrawideModuleLog.Start(") == 3
    folder = host / "bin/Debug/net8.0"
    (folder / "Other").mkdir()
    shutil.copyfile(root / "Renamed.dll", folder / "Renamed.dll")
    shutil.copyfile(root / "Proxy.dll", folder / "wrapper.dll")
    for name in ("RenoDX-test.addon64", "Other/RTSSHooks64.dll", "DiscordHook64.dll", "Unused.addon"):
        shutil.copyfile(root / "Empty.dll", folder / name)
    result = subprocess.run([folder / "Host.exe"], cwd=folder, stdout=subprocess.PIPE, check=True, timeout=25)
    log = result.stdout.decode("utf-8", errors="replace")
    assert log.count("=== Detected tools and mods ===") == 1 and "=== New modules ===" in log, log
    assert log.count("=== File details and SHA-256 ===") >= 2, log
    lines = log.splitlines()
    for i, line in enumerate(lines):
        if line.startswith("=== "):
            assert i >= 2 and not lines[i - 1] and lines[i - 2].strip(), log
    for info, digest in zip(lines, lines[1:]):
        if info.startswith("File: "):
            assert digest.startswith("SHA-256 " + info[6:].split(" | ")[0] + ": "), log
    for text in ("Module match (DXVK): Renamed.dll", "ReShade loaded: wrapper.dll", "RenoDX loaded (filename): RenoDX-test.addon64",
                 "File: Host.dll | location=game | product=Test Game | version=1.2.3.4",
                 "File: RTSSHooks64.dll | location=other", "File: dxgi.dll | location=system",
                 "Module match (Discord overlay): DiscordHook64.dll", "Module match (MelonLoader): MelonLoader.dll"):
        assert log.count(text) == 1, (text, log)
    for name in ("Host.dll", "Host.exe", "wrapper.dll", "DiscordHook64.dll"):
        digest = hashlib.sha256((folder / name).read_bytes()).hexdigest()
        assert log.count(f"SHA-256 {name}: {digest}") == 1, log
    assert not any(value in log for value in ("Unused.addon", "\\", "/", "diagnostics unavailable")), log
    print("Managed startup, file metadata, hashes, location and late detection passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="managed module log ") as temp:
        check(Path(temp))
