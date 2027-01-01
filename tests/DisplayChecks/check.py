"""Select the source checks and run the affected display comparisons."""
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys

TESTS = Path(__file__).resolve().parents[1]
SUPPORTED = {"glow", "stockGlow", "fixedClient", "stockClient", "frames", "moviePicture"}
PIXELS = runpy.run_path(str(TESTS / "DisplayChecks/pixels.py"))["compare"]
GAMES = {
    "CrowCountry": ("menus", "CrowCountry", "Test-CrowCountry.ps1"),
    "GestaltSteamCinder": ("rooms", "Gestalt", "Test-NarrowRooms.ps1"),
}
MOVIES = ("Constance", "ByeSweetCarole", "TinyTerrysTurboTrip", "ArkhamHorrorMothersEmbrace")


def needs_glow(plan, fix):
    if "noGlow" in plan:
        if "glow" in plan:
            raise ValueError("Use either glow or noGlow for this build.")
        if not isinstance(plan["noGlow"], str) or not plan["noGlow"].strip():
            raise ValueError("Explain why this build has no measurable glow to compare.")
        return False
    if "glow" in plan and not isinstance(plan["glow"], dict):
        raise ValueError("Specify glow as a measured light and tolerance.")
    return "glow" in plan or fix.suffix.lower() == ".asi"


def project_name(name, fix):
    names = {p.name for p in (TESTS.parent / "src").iterdir() if p.is_dir()}
    if name not in names:
        raise ValueError("Specify the exact game folder name under src.")
    stem = re.sub("[^a-z0-9]", "", fix.stem.lower()).removesuffix("ultrawide")
    for known in (*GAMES, *MOVIES):
        if stem == ("gestalt" if known == "GestaltSteamCinder" else known.lower()) and name != known:
            raise ValueError(f"Check display project. Expected {known} for {fix.name}.")
    return name


def execute(plan, fix, shell, trial, out, *, frame_check=None):
    project = project_name(plan["project"], fix)
    if ("pixels" in plan) == ("noPixels" in plan):
        raise ValueError("Describe pixel-dependent effects in pixels, or explain noPixels for this build.")
    glow = needs_glow(plan, fix)
    if "frames" in plan and frame_check is None:
        raise ValueError("Update the test launcher for Unity frame interval checks.")
    results = {}

    def check(name, cmd):
        proc = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        (out / (name + ".txt")).write_text(proc.stdout, encoding="utf-8")
        print(proc.stdout, end="", flush=True)
        results[name] = proc.returncode if proc.returncode in (0, 1) else 2
        return proc.stdout

    ps = [shell, "-NoProfile", "-NonInteractive", "-File"]
    video = ps + [TESTS / "VideoPlayback/Test-VideoPlayback.ps1", "-Game", project]
    if plan.get("playback") == "picture":
        video.append("-PictureOnly")
    elif type(plan.get("playback", False)) is not bool:
        raise ValueError("Use a boolean playback setting or 'picture' for a custom movie layout.")
    discovery = check("discovery", video + ["-Discover"])
    if results["discovery"]:
        raise ValueError(f"Cannot inspect {project} playback hooks. See {out / 'discovery.txt'}.")
    info = json.loads(discovery)
    if info["game"] != project:
        raise ValueError("Playback discovery examined a different project.")
    cases = {}
    isolated_height = False
    if project in GAMES:
        case, folder, script = GAMES[project]
        check(case + "-callback", ps + [TESTS / folder / script])
        cases[case] = [sys.executable, "-I", "-B", TESTS / folder / "compare.py"]
    if info["applicable"]:
        # An unclassified hook must be exercised together with its owner evidence.
        if info["status"] not in ("unclassified", "picture"):
            report = check("playback-callback", video)
            failures = [line for line in report.splitlines() if line.startswith("FAIL ")]
            isolated_height = len(failures) == 1 and failures[0].startswith("FAIL height ")
        if info["status"] in ("ready", "unclassified", "picture"):
            cases["playback"] = video + ["-Evidence"]
    if plan.get("playback") is True and info["status"] == "picture":
        raise ValueError("Playback buffer check required. A picture alone cannot verify the sizing callback.")
    if plan.get("playback") and "playback" not in cases:
        raise ValueError("Playback affected but unsupported. Add this project's hook and controls.")
    reuse = plan.get("reuse", {})
    if not isinstance(reuse, dict) or reuse.keys() - cases.keys():
        raise ValueError("Reuse must identify applicable comparisons.")
    if "pixels" in plan:
        results["pixels"], message = PIXELS(plan["pixels"], lambda req: trial("pixels", req)[0])
        print(f"pixels ({results['pixels']}): {message}", flush=True)
        (out / "pixels.txt").write_text(message, encoding="utf-8")
    else:
        reason = plan["noPixels"]
        if not isinstance(reason, str) or not reason.strip():
            raise ValueError("Explain why no pixel-dependent effect or buffer needs testing.")
        print("Pixel comparison outside this run: " + reason, flush=True)
    carried = []
    if glow:
        compare = runpy.run_path(str(TESTS / "DisplayChecks/glow.py"))["compare"]
        results["glow"], message = compare(plan.get("glow"), trial)
        print(f"Glow ({results['glow']}): {message}", flush=True)
        (out / "glow.txt").write_text(message, encoding="utf-8")
    elif "noGlow" in plan:
        print("Glow comparison outside this run: " + plan["noGlow"], flush=True)
    playback_manifest = None
    for case, command in cases.items():
        build = plan["build"]
        if case in reuse:
            if case == "playback" and info["status"] not in ("ready", "picture"):
                raise ValueError("Cannot reuse observations for an unclassified playback owner.")
            record = reuse[case]
            if not all(isinstance(record[k], str) and record[k].strip() for k in ("reason", "evidence")):
                raise ValueError("Supply both reason and prior evidence for reuse.")
            manifest = Path(record["evidence"])
            if not manifest.is_absolute() or not manifest.is_file():
                raise ValueError(f"Missing original {case} capture manifest.")
            original = json.loads(manifest.read_text(encoding="utf-8-sig"))
            if original["build"].split("+")[0] != build.split("+")[0]:
                raise ValueError("A changed game build needs fresh display evidence.")
            build = original["build"]
            carried.append(case)
            print(f"{case} carried forward for review: {record['reason']} ({manifest})", flush=True)
        else:
            details = {}
            if case == "playback":
                details = dict(sourceSha256=info["sourceSha256"], picture=True, pictureOnly=info["status"] == "picture")
            _, manifest = trial(case, details)
        check(case, command + [manifest, "--build" if case != "playback" else "-Build", build])
        if case == "playback":
            playback_manifest = manifest
    if "frames" in plan:
        results["frames"], message = frame_check(trial, plan["frames"])
        print(f"Frame intervals ({results['frames']}): {message}", flush=True)
        (out / "frames.txt").write_text(message, encoding="utf-8")
    # Preserve the strict prefix fault. A measured correction by another owner
    # can establish a passing playback path, never a passing prefix.
    blocking = results.copy()
    if isolated_height and results.get("playback") == 0 and results["playback-callback"] == 1:
        owner = json.loads(playback_manifest.read_text(encoding="utf-8-sig")).get("correctionOwner")
        if isinstance(owner, str) and owner.strip():
            del blocking["playback-callback"]
            print(f"Height failed in the prefix. Corrected before the first frame by {owner}.", flush=True)
    print(f"Display results (0 pass, 1 fault, 2 unverified): {results}", flush=True)
    (out / "results.json").write_text(json.dumps(dict(results=results, carried=carried), indent=2), encoding="utf-8")
    return 1 if 1 in blocking.values() else max(blocking.values())
