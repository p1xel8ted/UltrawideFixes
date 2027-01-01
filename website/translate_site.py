"""Build static translations from public, rendered release notes and descriptions."""
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
from html.parser import HTMLParser
import json
from pathlib import Path
import re
import shutil
import tempfile
import urllib.request
import zipfile

HERE = Path(__file__).parent
MODELS = json.loads((HERE / "models.json").read_text())
TECH = re.compile(r'https?://\S+|[\w.+\\/-]+\.(?:dll|ini|exe|xml|cfg|json|log|zip|rar|toml|txt|7z|asi|bat|cs)\b|'
                  r'[\w.:_-]*[\\/][\\/\w.-]+|(?:[a-zA-Z]\w*[a-z][A-Z]\w+)|'
                  r'\b(?:BepInEx|MelonLoader|Mono|IL2CPP|Windows|Steam(?: Deck)?|Unity|Harmony|GitHub|Nexus Mods|GOG|HUD|UI|FOV|FPS|F\d+|[A-Z]{2,}|\d[\d.:×x%-]*)\b')
WORDS = re.compile("[A-Za-z]{2,}")


class Strings(HTMLParser):
    def __init__(self, ui=False):
        super().__init__()
        self.ui = ui
        self.result = set()
        self.skip = 0

    def handle_starttag(self, tag, attrs):
        if tag in ("code", "pre", "style", "script", "svg", "kbd", "samp"):
            self.skip += 1
        if self.ui and not self.skip:
            for name, value in attrs:
                if name in ("aria-label", "placeholder", "title", "alt") and value:
                    self.handle_data(value)

    def handle_endtag(self, tag):
        if tag in ("code", "pre", "style", "script", "svg", "kbd", "samp"):
            self.skip = max(0, self.skip - 1)

    def handle_data(self, text):
        text = " ".join(text.split())
        if not self.skip and WORDS.search(text) and not text.startswith(("https:", "http:", "www.")):
            self.result.add(text)


def collect(root):
    text = Strings()
    for file in (root / "releases").glob("*.js"):
        row = json.loads(file.read_text(encoding="utf8").split(" = ", 1)[1].strip().rstrip(";"))
        text.feed(row.get("notes", ""))
        text.handle_data(row.get("retired") or "")
    for file in (root / "descriptions").glob("*/*.json"):
        text.feed(json.loads(file.read_text(encoding="utf8"))["html"])
    mods = root / "mods.json"
    for mod in json.loads(mods.read_text(encoding="utf8")) if mods.exists() else []:
        text.handle_data(mod["summary"])
        for _, note, *_ in mod["requirements"]:
            text.handle_data(note or "")
    return text.result


def engine(code, cache):
    import ctranslate2
    import sentencepiece
    url, digest = MODELS[code]
    src = cache / (code + ".zip")
    if not src.exists() or hashlib.sha256(src.read_bytes()).hexdigest() != digest:
        request = urllib.request.Request(url, headers={"User-Agent": "p1xel8ted.dev/1.0"})
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            downloaded = Path(tmp) / "model.zip"
            with urllib.request.urlopen(request, timeout=60) as response, downloaded.open("wb") as stream:
                shutil.copyfileobj(response, stream)
            if hashlib.sha256(downloaded.read_bytes()).hexdigest() != digest:
                raise ValueError("Unexpected translation model for " + code)
            downloaded.replace(src)
    folder = cache / code
    folder.mkdir(exist_ok=True)
    with zipfile.ZipFile(src) as archive:
        for name in archive.namelist():
            if "/model/" in name or name.endswith(("sentencepiece.model", "bpe.model")):
                archive.extract(name, folder)
    model = next(folder.glob("*/model"))
    translator = ctranslate2.Translator(str(model), compute_type="int8", intra_threads=2)
    if code == "pl":
        from subword_nmt.apply_bpe import BPE
        from sacremoses import MosesTokenizer, MosesDetokenizer
        with (model.parent / "bpe.model").open(encoding="utf8") as f:
            bpe = BPE(f)
        tokenizer, detokenizer = MosesTokenizer(lang="en"), MosesDetokenizer(lang="pl")
        def encode(s):
            return bpe.process_line(tokenizer.tokenize(s, return_str=True)).split()
        def decode(t):
            return detokenizer.detokenize(" ".join(t).replace("@@ ", "").split())
    else:
        sp = sentencepiece.SentencePieceProcessor(model_file=str(model.parent / "sentencepiece.model"))
        def encode(s):
            return sp.encode(s, out_type=str)
        def decode(t):
            return "".join(t).replace("▁", " ").strip()

    def translate(inputs):
        output = translator.translate_batch([encode(s) for s in inputs], beam_size=2,
            max_batch_size=32, max_decoding_length=220, replace_unknowns=True, no_repeat_ngram_size=4)
        return [decode(r.hypotheses[0]) for r in output]
    return translate


def split(text):
    return re.split(r"(?<=[.!?])\s+|(?<=;)\s+", text) if len(text) > 175 else [text]


def preserves_details(source, result):
    for pattern in (r"\d+", r"https?://\S+"):
        if sorted(re.findall(pattern, source)) != sorted(re.findall(pattern, result)):
            return False
    return all(token in result for token in TECH.findall(source))


def translate(code, sources, seed, cache):
    pending = sorted(sources - seed.keys())
    if not pending:
        return
    translate_batch = engine(code, cache)
    keys = sorted({s for text in pending for s in split(text) if len(s) < 520
                   and WORDS.search(TECH.sub("", s))}, key=len)
    out = {}
    for start in range(0, len(keys), 256):
        batch = keys[start:start+256]
        for src, result in zip(batch, translate_batch(batch)):
            if not result or len(result) > max(45, 3 * len(src)) or "<unk>" in result or re.search(r"(..+?)\1{3}", result):
                continue
            for token in set(TECH.findall(src)):
                if token not in result:
                    result = re.sub(re.escape(token), lambda _: token, result, flags=re.I)
            if preserves_details(src, result):
                out[src] = result
    for text in pending:
        joiner = "" if code in ("ja", "zh") else " "
        seed[text] = joiner.join(out.get(s, s) for s in split(text))


def write(file, values):
    file.parent.mkdir(exist_ok=True, parents=True)
    file.write_text(json.dumps(values, ensure_ascii=False, sort_keys=True, indent=1) + "\n", encoding="utf8")


def build_packs(root, cache=None, jobs=1, languages=MODELS, update=False):
    sources = collect(root)
    def build(code):
        ui = json.loads((HERE / "interface" / (code + ".json")).read_text(encoding="utf8"))
        file = HERE / "translations" / (code + ".json")
        seed = json.loads(file.read_text(encoding="utf8")) if file.exists() else {}
        if cache is not None:
            try:
                translate(code, sources - ui.keys(), seed, cache)
            except OSError as error:
                if update:
                    raise
                print(f"Could not load {code} model ({type(error).__name__}). Using saved translations.", flush=True)
        current = {s:seed[s] if preserves_details(s, seed[s]) else s for s in sources if s in seed}
        if update:
            write(file, current)
        # Unchanged fragments and protected strings fall through to the original.
        content = {s:t for s,t in current.items() if s != t and s not in ui}
        write(root / "locales" / (code + ".json"), {"ui":ui, "content":content})
        print(code, len(content), "translated fragments,", len(sources - current.keys() - ui.keys()), "pending", flush=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(build, languages))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--seed", action="store_true")
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--languages", nargs="+", choices=list(MODELS), default=MODELS)
    args = parser.parse_args()
    root = HERE / "_site"
    with tempfile.TemporaryDirectory() as tmp:
        build_packs(root, args.cache or Path(tmp), args.jobs, args.languages, args.seed)


if __name__ == "__main__":
    main()
