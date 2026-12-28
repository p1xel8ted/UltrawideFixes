"""Build an isolated x64 UMG reader, or emit the same API with the reader disabled."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
FIELDS = {"UObject": "Flags", "UWidget": "Slot", "UPanelSlot": "Content"}


class Rejected(ValueError):
    pass


def require(ok, reason):
    if not ok:
        raise Rejected(reason)


def single(items, reason):
    values = list(items)
    require(len(values) == 1, reason)
    return values[0]


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def discover(game):
    require(re.fullmatch(r"[\w -]+", game), "invalid dump key")
    if os.getenv("UNREAL_DUMPS"):
        roots = [Path(os.environ["UNREAL_DUMPS"])]
    else:
        roots = [Path(d) / "ReverseEngineering" / "Dumps" for d in os.listdrives()]
    return single((root / game for root in roots if (root / game / "dumper7").is_dir()),
                  "dump missing or ambiguous").resolve()


def amd64(exe):
    with exe.open("rb") as f:
        require(f.read(2) == b"MZ", "invalid module")
        f.seek(60)
        f.seek(struct.unpack("<I", f.read(4))[0])
        require(f.read(6) == b"PE\0\0\x64\x86", "expected x64 PE")
        f.seek(18, 1)
        require(f.read(2) == b"\x0b\x02", "expected PE32+")


def layout(metadata):
    lines = ['static_assert(sizeof(void*) == 8);']
    for name, field in FIELDS.items():
        t = single((t for t in metadata["structs"] if t["name"] == name), "type missing or ambiguous")
        m = single((m for m in t["members"] if m["name"] == field), "field missing or ambiguous")
        size, align, offset, width = t["size"], t["align"], m["offset"], m["size"]
        require(all(type(v) is int for v in (size, align, offset, width))
                and 0 <= offset <= size - width and width == (4 if field == "Flags" else 8)
                and m["count"] == 1 and m["pointer"] is (field != "Flags"), "invalid field layout")
        lines += [f"static_assert(sizeof(SDK::{name}) == {size});",
                  f"static_assert(alignof(SDK::{name}) == {align});",
                  f"static_assert(offsetof(SDK::{name}, {field}) == {offset});",
                  f"static_assert(sizeof(SDK::{name}::{field}) == {width});"]
    return "\n".join(lines)


def stage(root, tmp, extra=()):
    # Follow just the quoted dependencies. Compile the same bytes we fingerprint.
    todo = [root / "SDK" / name for name in ("UMG_classes.hpp", "CoreUObject_functions.cpp", *extra)]
    hashes = {}
    while todo:
        src = todo.pop().resolve(strict=True)
        rel = src.relative_to(root)
        key = rel.as_posix()
        if key in hashes:
            continue
        require(src.name != "SDK.hpp", "umbrella header rejected")
        data = src.read_bytes()
        hashes[key] = hashlib.sha256(data).hexdigest()
        dest = tmp / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        for inc in re.findall(rb'^\s*#\s*include\s*"([^"]+)"', data, re.M):
            todo.append(src.parent / inc.decode())
    return hashes


def inspect_dump(game, tmp):
    base = discover(game)
    current = single((p for p in (base / "dumper7").iterdir()
                      if p.is_dir() and "_OLD" not in p.name.upper()), "SDK missing or ambiguous")
    require(current.resolve().parent == base / "dumper7", "unexpected SDK root")
    mapping = single((current / "IDAMappings").glob("*.idmap"), "mapping missing or ambiguous")
    raw = (base / "unreal.json").read_bytes()
    meta = json.loads(raw)
    require(Path(meta["idmap"]).is_absolute() and mapping.stem == current.name and mapping.resolve() == Path(meta["idmap"]).resolve(strict=True)
            and mapping.resolve().is_relative_to(current) and mapping.stat().st_size, "mapping identity mismatch")
    exe = Path(meta["exe"])
    require(exe.is_absolute() and re.fullmatch(r"[\w .-]+\.exe", exe.name, re.I), "invalid module name")
    amd64(exe)
    root = current / "CppSDK"
    require(root.resolve() == root, "unexpected SDK link")
    hashes = stage(root, tmp)
    hashes["idmap"] = digest(mapping)
    hashes["metadata"] = hashlib.sha256(raw).hexdigest()
    evidence = hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()
    (tmp / "Layout.h").write_text(layout(meta))
    return dict(game=game, module=exe.name, build=current.name, captureSha256=digest(exe), evidence=evidence)


def select_function(tmp):
    # This generated TU also contains reflection dispatch and global lookups.
    # Admit only the field-only implementation. Never link Basic.cpp in a fix.
    source = (tmp / "SDK/CoreUObject_functions.cpp").read_bytes()
    body = single(re.findall(rb"bool\s+UObject::IsDefaultObject\(\)\s+const\s*"
                             rb"\{\s*return\s*\(Flags\s*&\s*EObjectFlags::ClassDefaultObject\);\s*\}",
                             source), "unsupported CoreUObject implementation")
    (tmp / "Selected.cpp").write_bytes(b'#include "CoreUObject_classes.hpp"\nnamespace SDK {\n' + body + b'\n}\n')


def msvc(tmp, commands):
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer"
    vs = subprocess.check_output([installer / "vswhere.exe", "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property",
                                  "installationPath"], text=True).strip()
    require(vs, "MSVC unavailable")
    setup = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    result = subprocess.run(f'call "{setup}" >nul && ' + " && ".join(commands),
                            shell=True, cwd=tmp, capture_output=True)
    if result.returncode:
        codes = re.findall(rb"error ((?:C|LNK)\d+)", result.stdout + result.stderr)
        raise Rejected("MSVC failure " + (codes[0].decode() if codes else "during setup or link"))


CL = "cl /nologo /std:c++20 /O2 /MT /EHsc /Gy /I SDK "


def compile_slot(tmp):
    select_function(tmp)
    shutil.copyfile(HERE / "slot.cpp", tmp / "slot.cpp")
    (tmp / "link.cpp").write_text('extern "C" void* UnrealPanelSlot(void*);\n'
                                  'int main(int, char** p) { return UnrealPanelSlot(p) != nullptr; }')
    msvc(tmp, [CL + "/c slot.cpp Selected.cpp",
               "lib /nologo /out:UnrealSlot.lib slot.obj Selected.obj",
               CL + "link.cpp UnrealSlot.lib"])


def build(manifest, out):
    out.mkdir(exist_ok=True, parents=True)
    header = out / "UnrealSlot.h"
    header.unlink(missing_ok=True)
    lib = out.resolve() / "UnrealSlot.lib"
    lib.unlink(missing_ok=True)
    try:
        expected = json.loads(manifest.read_bytes())
        with tempfile.TemporaryDirectory() as work:
            tmp = Path(work)
            actual = inspect_dump(expected["game"], tmp)
            require(actual == expected, "build or SDK fingerprint unverified")
            compile_slot(tmp)
            shutil.copyfile(tmp / lib.name, lib)
        config = ('#if defined(_M_X64) && !defined(_M_ARM64EC)\n'
                  f'#pragma comment(lib, "{lib.as_posix()}")\n#define UNREAL_SLOT_READY\n'
                  f'#define UNREAL_SLOT_MODULE "{actual["module"]}"\n'
                  f'#define UNREAL_SLOT_SHA256 "{actual["captureSha256"]}"\n'
                  '#else\n#define UNREAL_SLOT_REASON "unsupported architecture"\n#endif')
        print("UMG slot compiled and linked, runtime verification required")
    except (OSError, KeyError, TypeError, ValueError, struct.error, subprocess.SubprocessError) as exc:
        reason = str(exc) if isinstance(exc, Rejected) else "invalid or missing input"
        print("UMG slot disabled,", reason)
        config = f'#define UNREAL_SLOT_REASON "{reason}"'
    header.write_text("#pragma once\n" + config + "\n" + (HERE / "SlotApi.h").read_text())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    build(args.manifest, args.out)
