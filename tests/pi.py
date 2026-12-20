# SPDX-License-Identifier: AGPL-3.0-or-later
"""Native Linux runner tests. No graphical display, network or board required."""
import json
import os
from pathlib import Path
import pty
import select
import signal
import subprocess
import sys
import tempfile
import termios
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "build/pocketlte-pi"


def run(*args):
    return subprocess.check_output([APP, *args], timeout=10)


class PiTests(unittest.TestCase):
    def test_summaries(self):
        for scene, expected in {
            "meter": "SNR 4 dB", "stale": "SNR -- dB   Relative -- dB   Age 3 s",
            "compare": "B minus A: +6 dB", "study": "18/20 verified   20 observed   2 missed",
            "phone": "18 requests   16 replies   832 bytes   2 missed",
            "details": "16  deadline missed", "replay": "REPLAY (SIM)"
        }.items():
            with self.subTest(scene=scene):
                data = run("--demo", scene).decode()
                self.assertIn(expected, data)
                self.assertIn("SIM", data)
                self.assertIn("Radio OFF", data)

    def test_frames(self):
        for scene in "home meter stale compare study phone details replay".split():
            frame = run("--frame", scene)
            self.assertTrue(frame.startswith(b"P6\n240 135\n255\n"))
            self.assertEqual(len(frame.split(b"\n", 3)[3]), 240*135*3)
            reference = ROOT / "build" / (scene + ".ppm")
            self.assertEqual(frame, reference.read_bytes(), scene)

    def test_export(self):
        data = run("--phone-jsonl")
        fixture = (ROOT / "fixtures/sim/phone.jsonl").read_bytes()
        self.assertEqual(list(map(json.loads, data.splitlines())),
                         list(map(json.loads, fixture.splitlines())))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "phone.jsonl"
            path.write_bytes(data)
            result = subprocess.check_output(
                [sys.executable, ROOT / "host/analysis/plab.py", "summarize", path], timeout=10)
            s = json.loads(result)
            self.assertEqual((s["source"], s["requests"], s["replies"], s["total_bytes"],
                              s["median_rtt_ms"], s["p95_rtt_ms"]), ("sim", 18, 16, 832, 17, 24))

    def test_bad_inputs(self):
        for args in [[], ["--demo", "live"], ["--frame"], ["--phone-jsonl", "extra"]]:
            p = subprocess.run([APP, *args], stdin=subprocess.DEVNULL, capture_output=True, timeout=3)
            self.assertEqual((p.returncode, p.stdout), (2, b""))

    def test_keyboard_and_clock(self):
        self.session(False)

    def test_signal_restores_terminal(self):
        self.session(True)

    def session(self, interrupt):
        master, slave = pty.openpty()
        original = termios.tcgetattr(slave)
        proc = subprocess.Popen([APP], stdin=slave, stdout=slave, stderr=slave)
        def expect(marker):
            deadline = time.monotonic() + 5
            data = bytearray()
            while marker not in data:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([master], [], [], remaining)[0]:
                    self.fail(f"Missing {marker!r} in {data[-300:]!r}")
                data.extend(os.read(master, 4096))
        try:
            expect(b"> CLIENT")
            if interrupt:
                proc.send_signal(signal.SIGINT)
            else:
                os.write(master, b"\r\r")
                expect(b"SNR -- dB")
                expect(b"SNR 2 dB")
                os.write(master, b" ")
                expect(b"HELD")
                os.write(master, b"\x7f\x7fs\rs\r")
                expect(b"Enter to start synthetic phone")
                os.write(master, b"\r")
                expect(b"1 request   1 reply")
                os.write(master, b"\x7f\x7fw\r")
                expect(b"> PI BUILD")
                os.write(master, b"q")
            self.assertEqual(proc.wait(timeout=3), 0)
            self.assertEqual(termios.tcgetattr(slave), original)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
            os.close(master)
            os.close(slave)


if __name__ == "__main__":
    unittest.main()
