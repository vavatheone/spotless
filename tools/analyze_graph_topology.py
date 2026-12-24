"""Analyze structural output from probe_spotify_graph_topology.c without contacting Spotify."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import re

HEADER = re.compile(r"sample=(\d+) states=(\d+) tracks=(\d+) selected=(\d+) incoming_ref=(-?\d+)")
STATE = re.compile(r"state=(\d+) kind=(ad|track|unknown)((?: edge_(?:30|40|50|60|70)=-?\d+){5})")
EDGES = ("30", "40", "50", "60", "70")


@dataclass(frozen=True)
class State:
    kind: str
    edges: dict[str, int]


@dataclass(frozen=True)
class Snapshot:
    selected: int
    incoming_ref: int
    states: dict[int, State]
    track_count: int


def parse_snapshot(text: str) -> Snapshot:
    lines = text.splitlines()
    headers = [m for line in lines if (m := HEADER.fullmatch(line))]
    if len(headers) != 1:
        raise ValueError("Expected exactly one completed topology snapshot")
    _, count, tracks, selected, ref = map(int, headers[0].groups())
    if not 0 < count <= 37 or not 0 < tracks <= 12 or not 0 <= selected < count:
        raise ValueError("Snapshot bounds are invalid")
    states = {}
    for line in lines:
        if not line.startswith("state="):
            continue
        m = STATE.fullmatch(line)
        if not m:
            raise ValueError("Malformed state record")
        index, kind, edges = m.groups()
        index = int(index)
        if index in states or not 0 <= index < count:
            raise ValueError("Duplicate or out-of-range state")
        pairs = re.findall(r"edge_(\d+)=(\-?\d+)", edges)
        if tuple(key for key, _ in pairs) != EDGES:
            raise ValueError("Missing or reordered edges")
        values = {key: int(value) for key, value in pairs}
        if any(value < -1 or value >= count for value in values.values()):
            raise ValueError("Out-of-range edge")
        states[index] = State(kind, values)
    if len(states) != count:
        raise ValueError("Incomplete snapshot")
    return Snapshot(selected, ref, states, tracks)


def follow(snapshot: Snapshot, edge: str) -> tuple[str, tuple[int, ...]]:
    """Follow one validated edge type through ads. No playback semantics are assumed."""
    path: list[int] = []
    current = snapshot.selected
    while current not in path:
        path.append(current)
        state = snapshot.states[current]
        if state.kind == "track":
            return "track_reached", tuple(path)
        if state.kind != "ad":
            return "unknown_kind", tuple(path)
        current = state.edges[edge]
        if current == -1:
            return "no_validated_edge", tuple(path)
    return "cycle", tuple(path + [current])


def reference_dry_run(snapshot: Snapshot) -> tuple[str, tuple[int, ...]]:
    """Model the old reference filter against this snapshot, without modifying it."""
    ref = snapshot.incoming_ref
    if ref < 0 or ref >= len(snapshot.states):
        return "no_valid_reference", ()
    if snapshot.states[ref].kind != "ad":
        return "reference_is_not_ad", (ref,)
    from_ref = Snapshot(ref, ref, snapshot.states, snapshot.track_count)
    return follow(from_ref, "70")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("snapshot", type=Path, help="graph-topology.log from the read-only sampler")
    args = parser.parse_args()
    try:
        snapshot = parse_snapshot(args.snapshot.read_text(encoding="utf-8-sig"))
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"states={len(snapshot.states)} selected={snapshot.selected} "
          f"kind={snapshot.states[snapshot.selected].kind} incoming_ref={snapshot.incoming_ref}")
    for edge in EDGES:
        status, path = follow(snapshot, edge)
        print(f"edge_{edge}: {status}; path={' -> '.join(map(str, path))}")
    status, path = reference_dry_run(snapshot)
    print(f"reference_filter_snapshot: {status}; path={' -> '.join(map(str, path)) or 'none'}")
    print("Structural reachability does not establish a playable or accepted transition.")


if __name__ == "__main__":
    main()
