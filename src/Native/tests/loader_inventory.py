"""Compare known proxy DLLs beside a native executable with reviewed loader bytes.

Results are advisory. An extra copy on disk does not show which modules loaded.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import stat


# Keep in sync with LogLocalLoaders in NativeLog.h.
PROXIES = {
    "winmm.dll", "dinput8.dll", "version.dll", "dsound.dll", "winhttp.dll",
    "wininet.dll", "d3d8.dll", "d3d9.dll", "d3d10.dll", "d3d11.dll", "d3d12.dll",
    "ddraw.dll", "dxgi.dll", "opengl32.dll", "xinput1_3.dll", "xinput1_4.dll",
    "dinput.dll", "xinput1_1.dll", "xinput1_2.dll", "xinput9_1_0.dll", "xinputuap.dll",
}


def regular_file(path):
    for part in [*reversed(path.absolute().parents), path]:
        info = part.lstat()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            return None
    return info if stat.S_ISREG(info.st_mode) and info.st_nlink == 1 else None


def digest(path):
    try:
        before = regular_file(path)
        if not before:
            return None
        with path.open("rb") as stream:
            if not os.path.samestat(before, os.fstat(stream.fileno())):
                return None
            value = hashlib.file_digest(stream, "sha256").hexdigest()
        after = path.lstat()
        if (os.path.samestat(before, after) and before.st_size == after.st_size
                and before.st_mtime_ns == after.st_mtime_ns):
            return value
    except OSError:
        pass
    return None


def inventory(executable, approved):
    try:
        if not regular_file(executable):
            print("UNKNOWN executable (not a regular file)")
            return
        files = sorted((p for p in executable.parent.iterdir() if p.name.lower() in PROXIES),
                       key=lambda p: p.name.lower())
    except OSError:
        print("UNKNOWN executable or folder (unavailable)")
        return

    if not approved:
        print("UNVERIFIED loader baseline unavailable")
    for path in files:
        name = path.name.lower()
        if not approved:
            print(f"UNKNOWN {path.name} (no reviewed bytes)")
            continue
        actual = digest(path)
        if actual is None:
            print(f"UNKNOWN {path.name} (unreadable, changed or linked)")
        elif name in approved:
            if approved[name] is None:
                print(f"UNKNOWN {path.name} (reviewed source unavailable)")
            elif actual == approved[name]:
                print(f"OK {path.name}")
            else:
                print(f"DIFFERENT {path.name}")
        elif actual in approved.values():
            print(f"EXTRA {path.name} (matches reviewed loader bytes)")
        elif None in approved.values():
            print(f"UNKNOWN {path.name} (reviewed source unavailable)")
        else:
            print(f"UNKNOWN {path.name} (different bytes)")
    for name in sorted(approved.keys() - {p.name.lower() for p in files}):
        print(f"MISSING {name}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--loader", action="append", default=[], metavar="NAME=SHA256",
                        help="Approved proxy basename and SHA-256 or @reviewed-file. Repeat for each proxy.")
    args, extra = parser.parse_known_args(argv)
    if extra:
        parser.error("Unexpected arguments. Quote paths containing spaces.")
    approved = {}
    for spec in args.loader:
        name, _, value = spec.partition("=")
        name = name.lower()
        if name not in PROXIES or name in approved:
            parser.error("Specify each approved proxy basename once from " + ", ".join(sorted(PROXIES)))
        if value.startswith("@") and len(value) > 1:
            approved[name] = digest(Path(value[1:]))
        elif re.fullmatch("[a-fA-F0-9]{64}", value):
            approved[name] = value.lower()
        else:
            parser.error("Use NAME=SHA256 or NAME=@reviewed-file")
    inventory(args.executable, approved)


if __name__ == "__main__":
    main()
