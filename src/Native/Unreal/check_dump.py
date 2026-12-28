"""Check an existing local dump offline. Never runs the linked executable."""
import json
from pathlib import Path
import sys
import tempfile

import build


def check(game):
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        facts = build.inspect_dump(game, tmp)
        build.compile_slot(tmp)
        # Separately link the unmodified units. This executable stays in temp.
        sdk = build.discover(game) / "dumper7" / facts["build"] / "CppSDK/SDK"
        build.stage(sdk.parent, tmp, ("Basic.cpp", "Engine_functions.cpp"))
        build.msvc(tmp, [build.CL + "slot.cpp link.cpp SDK/Basic.cpp SDK/Engine_functions.cpp SDK/CoreUObject_functions.cpp "
                          "/Fe:offline.exe /link /OPT:REF"])
        print("Offline compile and link passed. Observations only, capture identity unverified.")
        facts["observedSha256"] = facts.pop("captureSha256")
        print(json.dumps(facts, indent=2))


if __name__ == "__main__":
    for key in sys.argv[1:]:
        check(key)
