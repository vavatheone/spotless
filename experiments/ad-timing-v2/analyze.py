#!/usr/bin/env python3
"""Summarize timestamped formatter observations without handling media."""
import argparse
import re
from pathlib import Path

EVENT = re.compile(r"t=(\d{8})\.(\d{9}) s=([0-9a-f]{2})")


def parse(lines):
    events = []
    for number, line in enumerate(lines, 1):
        match = EVENT.fullmatch(line.strip())
        if not match:
            raise ValueError(f"invalid record on line {number}")
        seconds, nanos, mask = match.groups()
        events.append((int(seconds) * 1_000_000_000 + int(nanos), int(mask, 16)))
    # Concurrent writes can appear out of timestamp order.
    return sorted(events)


def summarize(events):
    """Group contiguous observed selected-ad states, not individual ads."""
    groups = []
    active = None
    for timestamp, stage in events:
        selected_ad = bool(stage & 0x02) and bool(stage & 0x40)
        if selected_ad:
            if active is None:
                active = {"start": timestamp, "first_match": None, "events": 0}
                groups.append(active)
            active["events"] += 1
            # The original swap's request gate also required an ad-only key.
            if stage & 0x08 and active["first_match"] is None:
                active["first_match"] = timestamp
        else:
            active = None
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    args = parser.parse_args()
    try:
        events = parse(args.trace.read_text(encoding="ascii").splitlines())
    except (OSError, UnicodeError, ValueError) as error:
        parser.error(str(error))
    groups = summarize(events)
    print(f"Formatter records: {len(events)}; observed ad-state groups: {len(groups)}")
    for index, group in enumerate(groups, 1):
        match = group["first_match"]
        delay = "no matching request observed" if match is None else (
            f"first matching request +{(match - group['start']) / 1e6:.3f} ms"
        )
        print(f"Group {index}: {group['events']} records, {delay}")
    print("Formatter observations do not measure audible onset or distinguish consecutive ads.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
