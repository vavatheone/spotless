"""Stage only the 85582b5 build in build/016. Keep upstream's default target intact."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "016"
SOURCE = ROOT / "build" / "85582b5.js"
SHA = "46c765337789a1dcf06452e68e07c5061926b813773b94194169de13984f8535"
ORIGINAL = "bccd77047ca9bcda924c1de15f0d9990ce9eb420a5ea0733f5f75f27a47d5ebb"
OLD_RESULT = "a1657746d0b5d6df072fe95ee34d20fa6db9665578bc746eefc1d1aad05b52b4"
FRONT = OUT / "frontend/standalone"


def update(path, edits):
    text = path.read_text(encoding="utf-8")
    for old, new in edits:
        if old not in text:
            raise ValueError(f"{path.name}: missing {old}")
        text = text.replace(old, new)
    path.write_bytes(text.encode())


def main():
    if hashlib.sha256(SOURCE.read_bytes()).hexdigest() != SHA:
        raise ValueError("Unexpected Spotify TV frontend")
    for folder in ("payload", "tools", "frontend/standalone", "frontend/cache-analysis", "tests"):
        target = OUT / folder
        target.mkdir(parents=True, exist_ok=True)
        for f in (ROOT / folder).iterdir():
            if f.suffix in (".h", ".c", ".sh", ".py", ".js") and f.is_file():
                shutil.copyfile(f, target / f.name)
    shutil.copyfile(SOURCE, OUT / "frontend/spotifytv.js")
    update(FRONT / "standalone-shim.js", [
        ("cG, dG, TG and uG", "fG, vG, CG and mG"),
        ("})(cG, dG, TG, uG, lG, window);", "})(fG, vG, CG, mG, cG, window);")])
    update(FRONT / "test_patch.js", [
        ("cG: Base, dG: Ps5, TG: Linker, uG: Session", "fG: Base, vG: Ps5, CG: Linker, mG: Session"),
        ("lG() {}", "cG() {}")])
    update(FRONT / "build_patch.py", [
        (ORIGINAL, SHA), ("function OG(e)", "function PG(e)"),
        ('q$=W$,ji(', 'return ji('), ('q$=W$,window.__spotifyStandaloneController=W$,ji(',
                                        'return window.__spotifyStandaloneController=e,ji('),
        ("Tested on console with firmware 13.00", "Experimental 85582b5 for Spotify 01.016.000")])
    subprocess.run([sys.executable, str(FRONT / "build_patch.py")], check=True)
    metadata = json.loads((FRONT / "spotifytv.standalone.manifest.json").read_text())
    urls = [("f1b1b7e", "85582b5"), ("dabde9b04d44f0f634b7", "825bf774a8bd6309d0b9")]
    update(OUT / "payload/cache_format.h", urls + [(ORIGINAL, SHA), (OLD_RESULT, metadata["patched_sha256"])])
    update(OUT / "tests/test_watcher.py", urls)
    # Use the same synthetic format-16 fixture as the native integration tests.
    sys.path.insert(0, str(OUT / "tests"))
    from test_watcher import fixture
    cache = OUT / "frontend/cache-analysis"
    (cache / "spotifytv-record.original").write_bytes(fixture(
        SOURCE.read_bytes(), "https://tv.scdn.co/ps5/v2/85582b5/js/spotifytv.js", b"testonly"))


if __name__ == "__main__":
    main()
