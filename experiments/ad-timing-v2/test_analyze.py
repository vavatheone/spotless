import unittest
from analyze import parse, summarize


class TimingTests(unittest.TestCase):
    def test_out_of_order_records_and_match_delay(self):
        records = parse([
            "t=00000002.005000000 s=7b",
            "t=00000001.000000000 s=43",
            "t=00000003.000000000 s=d1",
        ])
        groups = summarize(records)
        self.assertEqual(len(groups), 1)
        self.assertEqual(groups[0]["events"], 2)
        self.assertEqual(groups[0]["first_match"] - groups[0]["start"], 1_005_000_000)

    def test_missing_match_and_separate_groups(self):
        groups = summarize([(1, 0x43), (2, 0x01), (3, 0x7b)])
        self.assertIsNone(groups[0]["first_match"])
        self.assertEqual(groups[1]["first_match"], 3)

    def test_invalid_records_are_rejected(self):
        with self.assertRaises(ValueError):
            parse(["SRSR"])
        self.assertEqual(summarize(parse([])), [])


if __name__ == "__main__":
    unittest.main()
