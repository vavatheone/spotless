import unittest
from tools.analyze_graph_topology import parse_snapshot, follow, reference_dry_run


def fixture(kinds, advance, selected=0):
    lines = [f"sample=0 states={len(kinds)} tracks={len(kinds)} selected={selected} incoming_ref=-1"]
    for i, kind in enumerate(kinds):
        lines.append(f"state={i} kind={kind} edge_30=-1 edge_40=-1 edge_50=-1 edge_60=-1 edge_70={advance[i]}")
    return "\n".join(lines)


class TopologyTests(unittest.TestCase):
    def test_ad_chain(self):
        snapshot = parse_snapshot(fixture(["ad", "ad", "track"], [1, 2, -1]))
        self.assertEqual(follow(snapshot, "70"), ("track_reached", (0, 1, 2)))
        self.assertEqual(follow(snapshot, "30"), ("no_validated_edge", (0,)))

    def test_cycle(self):
        snapshot = parse_snapshot(fixture(["ad", "ad"], [1, 0]))
        self.assertEqual(follow(snapshot, "70"), ("cycle", (0, 1, 0)))

    def test_unknown_stops(self):
        snapshot = parse_snapshot(fixture(["ad", "unknown", "track"], [1, 2, -1]))
        self.assertEqual(follow(snapshot, "70"), ("unknown_kind", (0, 1)))

    def test_reference_filter_requires_a_valid_ad_reference(self):
        text = fixture(["ad", "track"], [1, -1])
        self.assertEqual(reference_dry_run(parse_snapshot(text)), ("no_valid_reference", ()))
        snapshot = parse_snapshot(text.replace("incoming_ref=-1", "incoming_ref=0"))
        self.assertEqual(reference_dry_run(snapshot), ("track_reached", (0, 1)))
        snapshot = parse_snapshot(text.replace("incoming_ref=-1", "incoming_ref=1"))
        self.assertEqual(reference_dry_run(snapshot), ("reference_is_not_ad", (1,)))

    def test_rejects_bad_edges_and_incomplete_data(self):
        for data in (fixture(["ad"], [9]), fixture(["ad", "track"], [1, -1]).splitlines()[0]):
            with self.assertRaises(ValueError):
                parse_snapshot(data)


if __name__ == "__main__":
    unittest.main()
