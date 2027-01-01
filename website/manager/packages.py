"""Preview, back up and apply extracted plugin files in a selected game directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import tempfile

PLUGIN = re.compile(r"(?:BepInEx/plugins/(?:[^/]+/)*[^/]+\.(?:dll|json|cfg|ini)|"
                    r"BepInEx/config/(?:[^/]+/)*[^/]+\.cfg|Mods/[^/]+\.dll|"
                    r"[^/]+\.Ultrawide\.(?:asi|ini))", re.I)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def checked(root, name):
    if not PLUGIN.fullmatch(name) or "\\" in name or ":" in name or "\0" in name:
        raise ValueError(f"Not a supported plugin path: {name}")
    path = root
    for part in name.split("/"):
        if not part or part.endswith((" ", ".")) or os.path.isreserved(part):
            raise ValueError(f"Unsafe file name: {name}")
        path /= part
        if path.is_symlink() or path.is_junction():
            raise ValueError(f"Linked path: {name}")
    if not path.resolve().is_relative_to(root) or (path.exists() and not path.is_file()):
        raise ValueError(f"Invalid target: {name}")
    return path


def scan(root, package=False):
    if not root.is_dir():
        raise ValueError(f"Missing directory: {root}")
    files = {}
    def visit(folder):
        for path in folder.iterdir():
            name = path.relative_to(root).as_posix()
            if path.is_symlink() or path.is_junction():
                if package or PLUGIN.fullmatch(name) or path.is_dir() and name.lower().split("/")[0] in ("bepinex", "mods"):
                    raise ValueError(f"Linked path: {name}")
                continue
            if path.is_dir():
                if package or name.lower() in ("bepinex", "bepinex/plugins", "bepinex/config", "mods") or name.lower().startswith(("bepinex/plugins/", "bepinex/config/")):
                    visit(path)
            elif package or PLUGIN.fullmatch(name):
                files[name] = checked(root, name)
    visit(root)
    return files


def save(game, base, current):
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="plugins-", dir=base))
    hashes = {}
    for name, source in current.items():
        dest = folder / "files" / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        hashes[name] = digest(source)
        shutil.copy2(source, dest)
        if digest(dest) != hashes[name]:
            raise ValueError(f"Backup verification failed: {name}")
    data = {"game":str(game), "files":hashes}
    (folder / "snapshot.json").write_text(json.dumps(data, indent=2), encoding="utf8")
    print("Backup", folder)
    return folder


def load(game, snapshot):
    for path in (snapshot / "snapshot.json", snapshot / "files"):
        if path.is_symlink() or path.is_junction():
            raise ValueError("Linked backup path")
    data = json.loads((snapshot / "snapshot.json").read_text(encoding="utf8"))
    if Path(data["game"]) != game:
        raise ValueError("This backup belongs to another installation")
    files = {}
    for name, expected in data["files"].items():
        source = checked(snapshot / "files", name)
        if digest(source) != expected:
            raise ValueError(f"Backup changed: {name}")
        files[name] = source
    return files


def replace(source, dest, expected):
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as stream:
        stage = Path(stream.name)
    try:
        shutil.copyfile(source, stage)
        if digest(stage) != expected:
            raise ValueError(f"Source changed: {source.name}")
        os.replace(stage, dest)
    finally:
        stage.unlink(missing_ok=True)


def manage(game, backups, packages=(), restore=None, apply=False):
    game, backups = game.resolve(strict=True), backups.resolve()
    if not game.is_dir() or game == Path(game.anchor) or backups.is_relative_to(game) or game.is_relative_to(backups):
        raise ValueError("Choose a game folder and a separate backup location")
    if restore and packages:
        raise ValueError("Choose packages or a backup")
    sources = {}
    keys = set()
    for folder in packages:
        root = folder.resolve(strict=True)
        if root.is_relative_to(game) or game.is_relative_to(root) or backups.is_relative_to(root):
            raise ValueError("Stage packages outside the game")
        bundle = scan(root, True)
        if not bundle:
            raise ValueError("Empty package")
        for name, file in bundle.items():
            if name.casefold() in keys:
                raise ValueError(f"Packages overlap: {name}")
            keys.add(name.casefold())
            sources[name] = file
    if restore:
        sources = load(game, restore.resolve(strict=True))
    current = scan(game)
    if not packages and not restore:
        return save(game, backups, current)
    changes = []
    for name, src in sources.items():
        target = checked(game, name)
        old = digest(target) if target.exists() else None
        new = digest(src)
        if old != new:
            print("Update" if old else "Add", name)
            changes.append((name,src,old,new))
    if not changes:
        print("No changes")
        return
    if not apply:
        print("Preview only. Use --apply to write these files.")
        return
    backup = save(game, backups, current)
    done = []
    try:
        for name, src, old, new in changes:
            dest = checked(game, name)
            if (digest(dest) if dest.exists() else None) != old:
                raise ValueError(f"Installation changed: {name}")
            if old and digest(backup / "files" / name) != old:
                raise ValueError(f"Backup mismatch: {name}")
            replace(src, dest, new)
            done.append((name,old,new))
    except Exception:
        for name, old, new in reversed(done):
            dest = checked(game, name)
            if not dest.exists() or digest(dest) != new:
                continue
            if old:
                replace(backup / "files" / name, dest, old)
            else:
                dest.unlink()
        raise
    print("Applied", len(done), "files")
    return backup


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--backups", type=Path, default=Path.home() / "ModBackups")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--backup", action="store_true")
    mode.add_argument("--restore", type=Path)
    mode.add_argument("--install", type=Path, nargs="+", metavar="FOLDER")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    manage(args.game, args.backups, args.install or (), args.restore, args.apply)
