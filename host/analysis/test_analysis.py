# SPDX-License-Identifier: AGPL-3.0-or-later
import json
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

import fixtures
import plab as p
import schema

PHONE = fixtures.ROOT/"phone.jsonl"


class Reader(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.path = self.base/"stream"
        self.phone = p.read(PHONE)[1]

    def run_rows(self, rows, **kwargs):
        self.path.write_text("".join(map(p.encode, rows)))
        return p.summary(*p.read(self.path, **kwargs))

    def test_phone(self):
        s = p.summary(*p.read(PHONE))
        self.assertEqual((s["requests"], s["replies"], s["total_bytes"]), (18, 16, 832))
        self.assertEqual((s["median_rtt_ms"], s["p95_rtt_ms"], s["missed_deadlines"]), (17, 24, 2))

    def test_deadline(self):
        rows = self.phone
        rows[1].update(rtt_ms=500)
        rows[2].update(rtt_ms=501, status="late", reason="late", valid=False, duplicates=3)
        rows[8].update(status="pending", reason="pending")
        s = self.run_rows(rows)
        self.assertEqual([s[k] for k in ("late", "pending", "timeout", "duplicates",
                         "rtt_n", "missed_deadlines", "total_bytes")], [1, 1, 1, 3, 15, 2, 832])
        rows[2]["rtt_ms"] = 500
        with self.assertRaises(ValueError):
            self.run_rows(rows)

    def test_reject(self):
        for change in [dict(seq=1), dict(trial_id=1), dict(t_us=0), dict(source="wifi"),
                       dict(run_id="other"), dict(schema=2), dict(schema=True), dict(tx_bytes=-1),
                       dict(tx_bytes=True), dict(rtt_ms=None), dict(rtt_ms=float("inf")),
                       dict(units="seconds"), dict(rtt_s=1), dict(reason="sample-secret"),
                       dict(payload="sample-secret"), dict(password="sample-secret")]:
            with self.subTest(change=change), self.assertRaises(ValueError):
                rows = p.read(PHONE)[1]
                rows[2].update(change)
                self.run_rows(rows)
        self.phone[8]["rx_bytes"] = 1
        with self.assertRaises(ValueError):
            self.run_rows(self.phone)

    def test_pairs(self):
        s = p.summary(*p.read(fixtures.ROOT/"pairs.jsonl"))
        self.assertEqual([s[k] for k in ("scheduled", "accepted", "observed", "verified",
                         "misses", "verified_rate")], [20, 20, 20, 18, 2, .9])

    def test_censored(self):
        rows = fixtures.paired()[:7]
        rows[-1].update(kind="stop", status="stopped", reason="expired")
        rows[-1] = {k: rows[-1][k] for k in p.EVENTS["stop"]["required"]}
        for e in rows[1:-1]:
            e.update(reference="unknown", rx="unknown", status="expired", valid=False, reason="expired")
        s = self.run_rows(rows)
        self.assertEqual((s["unknown_reference"], s["censored"], s["misses"]), (5, 15, 0))
        self.assertIsNone(s["verified_rate"])
        rows[1].update(reference="observed")
        s = self.run_rows(rows)
        self.assertEqual((s["unknown_rx"], s["misses"]), (1, 0))

    def test_no_rtt(self):
        rows = [self.phone[0], self.phone[8], self.phone[-1]]
        rows[1]["seq"], rows[2]["seq"] = 1, 2
        self.assertIsNone(self.run_rows(rows)["p95_rtt_ms"])

    def test_windows(self):
        rows = fixtures.signal()
        s = self.run_rows(rows)
        self.assertEqual((s["A_median_db"], s["B_minus_A_db"], s["repeat_advised"]), (-2, 6, False))
        rows[4]["motion"] = "moving"
        self.assertTrue(self.run_rows(rows)["repeat_advised"])
        rows[18]["continuity"] = "changed"
        self.assertIsNone(self.run_rows(rows)["B_minus_A_db"])
        rows[18]["continuity"] = "same"
        for i in (3, 4, 5):
            rows[i].update(valid=False, status="missing", snr_db=None, reason="missing")
        self.assertEqual(self.run_rows(rows)["comparison"], "outage")

    def test_card(self):
        path = self.base/"run"
        fixtures.card(path)
        self.assertEqual(p.summary(*p.read(path))["losses"], 2)
        f = path/"E0000002.NDJ"
        f.write_bytes(f.read_bytes().replace(b"storage", b"timeout", 1))
        with self.assertRaisesRegex(ValueError, "integrity"):
            p.read(path)
        self.assertIn("partial", p.read(path, recover=True)[2])
        fixtures.card(path)
        (path/"END.JSN").unlink()
        with self.assertRaises(ValueError):
            p.read(path)
        self.assertIn("partial", p.read(path, recover=True)[2])

    def test_recover(self):
        path = self.base/"run"
        fixtures.card(path)
        f = (path/"E0000002.NDJ").rename(path/"E0000002.TMP")
        f.write_bytes(f.read_bytes()[:-7])
        before = {x: x.read_bytes() for x in path.iterdir()}
        with self.assertRaises(ValueError):
            p.read(path)
        run = p.read(path, recover=True)
        self.assertEqual(len(run[1]), 5)
        dest = self.base/"out"
        p.bundle(dest, run, "recover")
        self.assertIn("partial", p.replot(dest, self.base/"plot")["state"])
        self.assertEqual(before, {x: x.read_bytes() for x in path.iterdir()})
        with self.assertRaises(FileExistsError):
            p.bundle(dest, run, "recover")

    def test_invalid_prefix(self):
        for raw in [b'{"seq":1,"seq":2}\n', b'{}\n', b"\xff\n", b"x"*4097, b'{"bad":']:
            self.path.write_bytes(PHONE.read_bytes().splitlines(True)[0]+raw+PHONE.read_bytes())
            self.assertEqual(len(p.read(self.path, recover=True)[1]), 1)

    def test_import(self):
        rows = [dict(schema=1, board="K132-Adv", source="sim", run_id="demo-1", seq=i, t_us=i,
                     **event) for i, event in enumerate([dict(kind="start", tool="phone", fixture="demo", tick_ms=1),
                     dict(kind="app_test", trial_id=1, transport="WIFI", tx_bytes=32, rx_bytes=16,
                          rtt_ms=3, status="ok"), dict(kind="stop", reason="complete")])]
        s = self.run_rows(rows, prototype=True)
        self.assertEqual((s["total_bytes"], s["observer"], s["missed_deadlines"]), (48, "unknown", None))
        rows[1] = dict({k: rows[1][k] for k in ("schema", "board", "source", "run_id", "seq", "t_us")},
                       kind="trial", trial_id=1, reference="observed", rx="ok", direction="pair")
        s = self.run_rows(rows, prototype=True)
        self.assertEqual((s["scheduled"], s["local_unknown"]), (None, 1))
        rows[1]["source"] = "lab"
        with self.assertRaises(ValueError):
            self.run_rows(rows, prototype=True)

    def test_compare(self):
        a = self.run_rows(self.phone)
        self.assertEqual(p.compare(a, a)["B_minus_A"]["median_rtt_ms"], 0)
        with self.assertRaises(ValueError):
            p.compare(a, dict(a, source="wifi"))

    def test_frozen(self):
        self.assertEqual(schema.schema, p.SPEC)
        self.assertEqual(fixtures.paired(), p.read(fixtures.ROOT/"pairs.jsonl")[1])
        self.assertEqual(fixtures.signal(), p.read(fixtures.ROOT/"windows.jsonl")[1])

    def test_bundle(self):
        for name in ("a", "b"):
            dest = self.base/name
            subprocess.run([sys.executable, "-I", p.__file__, "bundle", PHONE, dest],
                           check=True, capture_output=True)
            for line in (dest/"SHA256SUMS").read_text().splitlines():
                digest, file = line.split("  ")
                self.assertEqual(p.sha((dest/file).read_bytes()), digest)
            subprocess.run([sys.executable, "-I", "plab.py", "replot", ".", "copy"],
                           cwd=dest, check=True, capture_output=True)
            self.assertEqual((dest/"copy/counts.svg").read_bytes(), (dest/"plots/counts.svg").read_bytes())
            self.assertEqual((dest/"copy/readings.svg").read_bytes(), (dest/"plots/readings.svg").read_bytes())
            ET.parse(dest/"copy/readings.svg")
            self.assertIn("SIM", ET.parse(dest/"copy/counts.svg").getroot()[0].text)
        self.assertEqual((self.base/"a/SHA256SUMS").read_bytes(), (self.base/"b/SHA256SUMS").read_bytes())


if __name__ == "__main__":
    unittest.main()
