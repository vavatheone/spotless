"""Generate isolated watcher inputs using the existing pinned patch builder."""
import hashlib
import json
import runpy
from pathlib import Path
from build import ROOT, HERE, EXPECTED, anchors_and_boot

STAGE = ROOT / "build/016"
OUT = HERE / "out/payload"


def main():
    builder = runpy.run_path(str(STAGE / "frontend/standalone/build_patch.py"))
    make = builder["make_patch"]
    original_header = make.__globals__["payload_header"]
    captured = []

    def capture(source, result, ordered):
        captured.extend(ordered)
        return original_header(source, result, ordered)

    make.__globals__["payload_header"] = capture
    source = (STAGE / "frontend/spotifytv.js").read_bytes()
    baseline, manifest, _ = make(source, (STAGE / "frontend/standalone/standalone-shim.js").read_bytes())
    if hashlib.sha256(baseline).hexdigest() != EXPECTED:
        raise ValueError("Unexpected baseline")
    anchors, boot = anchors_and_boot()
    edits = []
    for start, stop, replacement, name in captured:
        if name == "explicit-standalone-mode":
            replacement = boot.encode() + replacement
        edits.append((start, stop, replacement, name))
    for index, (old, new) in enumerate(anchors):
        old, new = old.encode(), new.encode()
        if source.count(old) != 1:
            raise ValueError("Unexpected source anchor")
        start = source.index(old)
        edits.append((start, start + len(old), new, f"ad-mute-v2-{index}"))
    edits.sort()
    if any(a[1] > b[0] for a, b in zip(edits, edits[1:])):
        raise ValueError("Overlapping edits")
    result = source
    for start, stop, replacement, _ in reversed(edits):
        result = result[:start] + replacement + result[stop:]
    digest = hashlib.sha256(result).hexdigest()
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "ui_patch.h").write_text(original_header(source, result, edits), encoding="utf-8")
    cache = (STAGE / "payload/cache_format.h").read_text(encoding="utf-8")
    if cache.count(EXPECTED) != 1:
        raise ValueError("Unexpected cache digest")
    (OUT / "cache_format.h").write_text(cache.replace(EXPECTED, digest), encoding="utf-8")
    watcher = (STAGE / "payload/watcher.c").read_text(encoding="utf-8")
    (OUT / "watcher.c").write_text(watcher.replace("/data/spotless-session", "/data/spotless-ad-mute-v2"), encoding="utf-8")
    (HERE / "out/spotifytv.ad-mute-v2.js").write_bytes(result)
    (HERE / "out/manifest.json").write_text(json.dumps({
        "baseline_sha256": EXPECTED,
        "output_sha256": digest,
        "scope": "Experimental local ad muting; unverified on console",
    }, indent=2) + "\n", encoding="utf-8")
    print("Generated payload inputs, frontend SHA-256", digest)


if __name__ == "__main__":
    main()
