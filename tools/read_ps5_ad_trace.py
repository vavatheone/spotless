"""Read only Spotless's diagnostic key from the PS5 WebKit storage, in memory."""
import json
import argparse
import sqlite3
import struct
import tempfile
import urllib.parse
import urllib.request
from pathlib import Path

BASE = "http://192.168.1.95:8888/fs?path="
STORAGE = ("/mnt/sandbox/PPSA05688_000/download0/webkit/local/"
           "https_api-partner.spotify.com_0.localstorage")


def fetch(path):
    with urllib.request.urlopen(BASE + urllib.parse.quote(path, safe=""), timeout=10) as response:
        return response.read()


def merged_database(main, wal):
    if not wal:
        return main
    if len(wal) < 32 or struct.unpack_from(">I", wal)[0] not in (0x377F0682, 0x377F0683):
        raise ValueError("Invalid SQLite WAL header")
    page_size = struct.unpack_from(">I", wal, 8)[0]
    if page_size < 512 or page_size > 65536 or page_size & (page_size - 1):
        raise ValueError("Invalid SQLite page size")
    frames, committed = [], 0
    for offset in range(32, len(wal) - 23 - page_size, 24 + page_size):
        if wal[offset + 8:offset + 16] != wal[16:24]:
            break
        page, size = struct.unpack_from(">II", wal, offset)
        if not page or page > 100000:
            raise ValueError("Invalid WAL page number")
        frames.append((page, wal[offset + 24:offset + 24 + page_size]))
        if size:
            committed = len(frames)
    image = bytearray(main)
    for page, data in frames[:committed]:
        end = page * page_size
        if end > len(image):
            image.extend(b"\0" * (end - len(image)))
        image[end - page_size:end] = data
    image[18:20] = b"\x01\x01"  # The in-memory copy has no WAL sidecar.
    return bytes(image)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="15", help="Spotless ad trace version")
    key = "spotless.adTrace.v" + parser.parse_args().version
    database = merged_database(fetch(STORAGE), fetch(STORAGE + "-wal"))
    def print_trace(connection):
        keys = (key, key.encode(), key.encode("utf-16le"), key.encode("utf-16be"))
        rows = connection.execute("SELECT value FROM ItemTable WHERE key IN (?,?,?,?)", keys).fetchall()
        if not rows:
            print("No Spotless trace found in this origin's storage.")
            return
        for (value,) in rows:
            if isinstance(value, bytes):
                for encoding in ("utf-8", "utf-16le", "utf-16be"):
                    try:
                        value = json.loads(value.decode(encoding))
                        break
                    except (UnicodeError, ValueError):
                        pass
                else:
                    raise ValueError("Unrecognized trace encoding")
            else:
                value = json.loads(value)
            print(json.dumps(value, ensure_ascii=True))

    if hasattr(sqlite3.Connection, "deserialize"):
        connection = sqlite3.connect(":memory:")
        try:
            connection.deserialize(database)
            print_trace(connection)
        finally:
            connection.close()
        return

    # Older Python builds lack Connection.deserialize(). Materialize the
    # already-merged database only in a private, short-lived temp directory,
    # and open it read-only so Spotify storage is not modified.
    with tempfile.TemporaryDirectory(prefix="spotless-trace-") as temp_dir:
        path = Path(temp_dir) / "localstorage.sqlite"
        path.write_bytes(database)
        connection = sqlite3.connect(path.as_uri() + "?mode=ro", uri=True)
        try:
            print_trace(connection)
        finally:
            connection.close()


if __name__ == "__main__":
    main()
