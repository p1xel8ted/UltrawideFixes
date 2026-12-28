"""Only the synthetic executable is run."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import build


class Fixture(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory(prefix="slot test ")
        self.addCleanup(work.cleanup)
        self.base = Path(work.name)
        env = patch.dict(os.environ, UNREAL_DUMPS=work.name)
        env.start()
        self.addCleanup(env.stop)
        self.game = self.base / "Fixture"
        self.dumps = self.game / "dumper7"
        current = self.dumps / "Test"
        (self.dumps / "Test_OLD").mkdir(parents=True)
        mapping = current / "IDAMappings/Test.idmap"
        mapping.parent.mkdir(parents=True)
        mapping.write_bytes(b"fixture")
        self.sdk = current / "CppSDK/SDK"
        self.sdk.mkdir(parents=True)
        (self.sdk / "CoreUObject_classes.hpp").write_text("""
#pragma once
#include <cstddef>
namespace SDK {
enum EObjectFlags { ClassDefaultObject = 1 };
struct UObject { EObjectFlags Flags; bool IsDefaultObject() const; };
}
""")
        (self.sdk / "UMG_classes.hpp").write_text("""
#include "CoreUObject_classes.hpp"
namespace SDK {
struct UPanelSlot;
struct UWidget : UObject { UPanelSlot* Slot; };
struct UPanelSlot : UObject { UWidget* Content; };
}
""")
        self.source = self.sdk / "CoreUObject_functions.cpp"
        self.source.write_text("""
bool UObject::IsDefaultObject() const { return (Flags & EObjectFlags::ClassDefaultObject); }
#error Unselected methods must never compile
""")
        self.exe = self.base / "Fixture.exe"
        self.exe.write_bytes(b"MZ" + bytes(58) + (64).to_bytes(4, "little")
                             + b"PE\0\0\x64\x86" + bytes(18) + b"\x0b\x02")
        self.meta = dict(exe=str(self.exe), idmap=str(mapping), structs=[])
        for name, field in build.FIELDS.items():
            ptr = field != "Flags"
            member = dict(name=field, size=8 if ptr else 4, count=1, pointer=ptr, offset=8 if ptr else 0)
            self.meta["structs"].append(dict(name=name, size=16 if ptr else 4,
                                             align=member["size"], members=[member]))
        self.manifest = self.base / "UnrealSlot.json"
        self.out = self.base / "out"
        self.pin()

    def pin(self):
        (self.game / "unreal.json").write_text(json.dumps(self.meta))
        with tempfile.TemporaryDirectory() as work:
            self.manifest.write_text(json.dumps(build.inspect_dump("Fixture", Path(work))))

    def check(self, ready=False):
        build.build(self.manifest, self.out)
        self.assertEqual((self.out / "UnrealSlot.lib").exists(), ready)
        self.assertEqual("#define UNREAL_SLOT_READY" in (self.out / "UnrealSlot.h").read_text(), ready)

    def run_fixture(self):
        shutil.copyfile(build.HERE / "fixture.cpp", self.base / "fixture.cpp")
        build.msvc(self.base, ['cl /nologo /MT /EHsc /Iout /I"Fixture/dumper7/Test/CppSDK" fixture.cpp /Fe:run.exe'])
        subprocess.run([self.base / "run.exe"], check=True, cwd=self.base)

    def test_reader_and_stale_rebuild(self):
        self.check(True)
        self.run_fixture()
        self.exe.write_bytes(self.exe.read_bytes() + b"changed")
        self.check()
        self.run_fixture()

    def test_unverified_or_missing(self):
        self.manifest.write_text('{"game":"Fixture"}')
        self.check()
        self.manifest.unlink()
        self.check()

    def test_ambiguity(self):
        (self.dumps / "Other").mkdir()
        self.check()

    def test_mapping(self):
        self.meta["idmap"] = str(self.exe)
        (self.game / "unreal.json").write_text(json.dumps(self.meta))
        self.check()

    def test_architecture(self):
        self.exe.write_bytes(self.exe.read_bytes().replace(b"\x64\x86", b"\x4c\x01"))
        with self.assertRaisesRegex(ValueError, "x64"):
            self.pin()

    def test_changed_source(self):
        self.source.write_text("unverified")
        self.check()
        self.pin()
        self.check()

    def test_layout(self):
        self.meta["structs"][1]["members"][0]["offset"] = 0
        self.pin()
        self.check()
        self.assertRegex((self.out / "UnrealSlot.h").read_text(), r"MSVC failure C(2338|2607)")


if __name__ == "__main__":
    unittest.main()
