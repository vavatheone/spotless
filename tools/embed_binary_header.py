#!/usr/bin/env python3
"""Embed a small raw x86-64 code image as a C byte array."""
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: embed_binary_header.py INPUT.bin OUTPUT.h", file=sys.stderr)
        return 2
    source, destination = map(Path, sys.argv[1:])
    data = source.read_bytes()
    if not data or len(data) > 4096:
        raise SystemExit(f"invalid code image size: {len(data)} bytes")
    lines = ["#pragma once", "static const unsigned char spotless_http_stub[] = {"]
    for offset in range(0, len(data), 12):
        chunk = data[offset:offset + 12]
        lines.append("    " + ", ".join(f"0x{value:02x}" for value in chunk) + ",")
    lines.extend(["};", "#define SPOTLESS_HTTP_STUB_SIZE sizeof(spotless_http_stub)", ""])
    destination.write_text("\n".join(lines), encoding="ascii")
    print(f"embedded {len(data)} bytes into {destination}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
