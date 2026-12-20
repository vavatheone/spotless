"""Synthetic fixtures only. No Spotify application or console connection."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_watcher import fixture

ROOT = Path(__file__).resolve().parents[1]


class StartupTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.binary = Path(cls.temp.name) / "check"
        subprocess.run([os.environ.get("SPOTLESS_TEST_CC", "cc"), "-std=c11",
                        "-D_DEFAULT_SOURCE", "-DHOST_TEST", "-O2", "-Wall",
                        "-Wextra", "-Werror", "-Wno-unused-function",
                        str(ROOT / "payload/diagnose.c"), "-o", cls.binary], check=True)

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cache = self.root / "cache/Version 16"

    def report(self):
        return subprocess.check_output([self.binary], cwd=self.root, text=True)

    def test_missing_and_different_cache(self):
        self.assertIn("diskcache_errno=", self.report())
        (self.root / "cache/Version 15").mkdir(parents=True)
        self.assertIn("versions=15,", self.report())
        self.assertIn("nanoDNS log unavailable", self.report())

    def test_mixed_cache(self):
        d = self.cache / "Records" / ("A"*40) / "Resource"
        d.mkdir(parents=True)
        (self.cache / "salt").write_bytes(b"12345678")
        for letter, suffix in zip("ABCDE", [
            "ad3ec52/js/spotifytv.js", "ad3ec52/css/spotifytv.css",
            "ad3ec52/js/vendors.7a43c6f3806ab84ab1b8.js",
            "abcdef0/js/spotifytv.js", "private/user"]):
            url = "https://tv.scdn.co/ps5/v2/" + suffix
            (d / (letter*40)).write_bytes(fixture(b"test", url, b"12345678"))
        (d / ("F"*40)).write_bytes(b"malformed")
        before = {p: p.read_bytes() for p in d.iterdir()}
        report = self.report()
        self.assertIn("files=6 decoded=5", report)
        self.assertIn("ad3ec52(js=1 vendor=1 css=1)", report)
        self.assertIn("other_js=1 example=abcdef0", report)
        self.assertNotIn("private", report)
        self.assertEqual(before, {p: p.read_bytes() for p in d.iterdir()})

    def test_dns_counts_and_redaction(self):
        (self.root / "nanodns.log").write_text(
            "[nanodns] response via=override id=0x1234 qname=tv.scdn.co qtype=A(1) rcode=NOERROR(0) answers=1 authority=0\n"
            "[nanodns] response via=1.1.1.1 id=0x1234 qname=tv.scdn.co qtype=A(1) rcode=NOERROR(0) answers=1 authority=0\n"
            "[nanodns] response via=1.1.1.1 id=0x1234 qname=tv.scdn.co qtype=AAAA(28) rcode=NOERROR(0) answers=0 authority=0\n"
            "[nanodns] all upstreams failed for api-partner.spotify.com\n"
            "[nanodns] all upstreams failed for api-partner.spotify.com.private\n")
        report = self.report()
        self.assertIn("tv.scdn.co overrides=1 answered=1 empty_or_error=1 upstream_failures=0", report)
        self.assertIn("api-partner.spotify.com overrides=0 answered=0 empty_or_error=0 upstream_failures=1", report)
        self.assertNotIn("0x1234", report)
        self.assertNotIn("private", report)
