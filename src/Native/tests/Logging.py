"""Run the inactive ASI in disposable hosts for one architecture or both."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SRC = Path(__file__).resolve().parents[2]


def build(root, bits):
    arch = "x86" if bits == 32 else "x64"
    print(f"Building {arch} starter", flush=True)
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer"
    vs = subprocess.check_output([installer / "vswhere.exe", "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True).strip()
    setup = Path(vs) / f"VC/Auxiliary/Build/vcvars{bits}.bat"
    (root / "Host.cpp").write_text("""
#include <NativeLog.h>
static_assert(sizeof(void*) * 8 == EXPECT_BITS, "Wrong host architecture");
int main(int argc, char** argv)
{
    if (argc != 3 || StartLog(GetModuleHandleW(nullptr))) return 1;
    HMODULE module = LoadLibraryA(argv[1]);
    if (!module) return 2;
    auto finish = (int (*)(const char*))GetProcAddress(module, "Finish");
    if (!finish || finish(argv[2])) return 3;
    puts("completed");
    fflush(stdout);
    getchar();
}
""")
    shutil.copytree(SRC / "_Template/Native", root / "_Template/Native")
    subprocess.run(["pwsh", "-NoProfile", "-File", shutil.copy(SRC / "new-fix.ps1", root),
                    "-Name", "Scratch", "-Native", arch], check=True)
    project = root / "Scratch"
    # Let the host wait for the actual startup thread even if file logging failed.
    code = project / "dllmain.cpp"
    source = code.read_text().replace("BOOL WINAPI DllMain", "static HANDLE worker;\nBOOL WINAPI DllMain")
    source = source.replace("CloseHandle(thread);", "worker = thread;")
    code.write_text(source + """
#include <tests/WaitForHashes.h>
extern "C" __declspec(dllexport) int Finish(const char* marker)
{
    if (WaitForSingleObject(worker, 5000) != WAIT_OBJECT_0) return 1;
    CloseHandle(worker);
    if (!WaitForHashes()) return 2;
    Log("session %s", marker);
    return 0;
}
""")
    # Build-Native.ps1 runs this test, so compile the disposable starter directly.
    asi = project / "bin/Scratch.Ultrawide.asi"
    asi.parent.mkdir()
    mh = SRC / "MVCI/minhook"
    sources = [mh / "src" / name for name in ("buffer.c", "hook.c", "trampoline.c", f"hde/hde{bits}.c")]
    compiler = ["cl", "/nologo", "/MT", "/EHsc", "/I", SRC / "Native"]
    subprocess.run(["cmd.exe", "/d", "/c", "call", setup, "&&",
                    *compiler, f"/DEXPECT_BITS={bits}", "Host.cpp", "&&",
                    *compiler, "/LD", "/O2", "/I", mh / "include", code, *sources,
                    f"/Fe{asi.relative_to(root)}", "user32.lib", "version.lib"],
                   cwd=root, check=True, env={**os.environ, "PATH": str(installer) + os.pathsep + os.environ["PATH"]})
    return asi


@contextmanager
def running_host(root, asi, marker, *, interrupt=False):
    with subprocess.Popen([root / "Host.exe", asi, marker], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as host, ThreadPoolExecutor(1) as reader:
        try:
            ready = reader.submit(host.stdout.readline).result(timeout=10)
            assert ready.strip() == "completed" and host.poll() is None
            yield host
            assert host.poll() is None
            if interrupt:
                host.kill()
            else:
                host.stdin.close()
            code = host.wait(timeout=10)
            assert (code != 0) == interrupt
        finally:
            # Stop the child before joining a reader still waiting for its signal.
            if host.poll() is None:
                host.kill()
                host.wait(timeout=10)


def exercise(root, asi):
    log = asi.with_suffix(".log")
    backup = log.with_suffix(".log.bak")
    second = asi.with_name(asi.stem + "-2.log")
    sentinel = log.with_suffix(".other.log")
    sentinel.write_bytes(b"unrelated")
    initial = set(asi.parent.iterdir())

    def check_files():
        assert sentinel.read_bytes() == b"unrelated"
        assert set(asi.parent.iterdir()) <= initial | {log, backup, second}

    def launch(marker, module=asi):
        result = subprocess.run([root / "Host.exe", module, marker], input="", text=True,
                                capture_output=True, timeout=10, check=True)
        assert result.stdout.strip() == "completed"
        check_files()

    def session(marker, path=log):
        current = path.read_bytes()
        for heading in (b"Startup", b"Game and system", b"Graphics and loaded mods", b"File details and SHA-256", b"Fix activity"):
            assert b"=== " + heading + b" ===" in current, current
        assert current.count(b"Graphics libraries loaded: ") == 1
        assert b"No verified targets" in current and current.count(b"session ") == 1
        assert current.endswith(f"session {marker}\r\n".encode())
        assert str(root).encode() not in current
        return current

    previous = None
    for marker in ("one", "two", "three"):
        launch(marker)
        current = session(marker)
        assert (backup.read_bytes() if backup.exists() else None) == previous
        print(f"PASS current={marker}, previous={previous.split()[-1].decode() if previous else 'none'}")
        previous = current

    for marker, interrupt in (("normal", False), ("interrupted", True)):
        with running_host(root, asi, marker, interrupt=interrupt) as host:
            active = session(marker)
            assert backup.read_bytes() == previous
        assert (log.read_bytes(), backup.read_bytes()) == (active, previous)
        check_files()
        fresh = f"after-{marker}"
        launch(fresh)
        previous = session(fresh)
        assert backup.read_bytes() == active
        print(f"PASS relaunch after {marker} exit ({host.returncode}): byte-identical backup "
              f"({len(active)} bytes), only session {fresh}, sentinel unchanged")

    assert not second.exists()
    originals = log.read_bytes(), backup.read_bytes()
    with backup.open("rb"):
        launch("locked")
    assert originals == (log.read_bytes(), backup.read_bytes())
    session("locked", second)
    print("PASS locked backup: session in the second log, both logs and sentinel unchanged")

    with running_host(root, asi, "owner"):
        active = session("owner")
        launch("contender")
        assert (log.read_bytes(), backup.read_bytes()) == (active, originals[0])
        session("contender", second)
        with running_host(root, asi, "waiting"):
            waiting = session("waiting", second)
            launch("third")
            assert (log.read_bytes(), backup.read_bytes(), second.read_bytes()) == (active, originals[0], waiting)
    print("PASS concurrent launch: owner and backup unchanged, contender in the second log, third completed without one")

    renamed = asi.with_suffix(".dll")
    shutil.copyfile(asi, renamed)
    initial.add(renamed)
    launch("invalid", renamed)
    assert (log.read_bytes(), backup.read_bytes()) == (active, originals[0])
    print("PASS non-ASI module: no writes")

    backup.unlink()
    backup.mkdir()
    launch("directory")
    assert log.read_bytes() == active and backup.is_dir()
    session("directory", second)
    second.unlink()
    second.mkdir()
    launch("directories")
    assert log.read_bytes() == active and backup.is_dir() and second.is_dir()
    print("PASS backup is a directory: session in the second log, or none if that is a directory too")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arch", choices=("x86", "x64"), help="test just the selected build architecture")
    arch = parser.parse_args().arch
    for name, bits in (("x86", 32), ("x64", 64)):
        if arch and arch != name:
            continue
        with tempfile.TemporaryDirectory(prefix="native logs ") as folder:
            root = Path(folder)
            exercise(root, build(root, bits))
        print(f"Native log recovery passed ({bits}-bit)", flush=True)
