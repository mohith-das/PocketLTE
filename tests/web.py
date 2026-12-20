# SPDX-License-Identifier: AGPL-3.0-or-later
"""Exercise a temporary loopback server only, with no LAN listener."""
from http.client import HTTPConnection
from io import BytesIO
from pathlib import Path
import shutil
import subprocess
import sys
import threading
import unittest
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "web"))
from serve import App


class WebTests(unittest.TestCase):
    def setUp(self):
        self.app = App("lo", 0)
        self.assertEqual(self.app.server_address[0], "127.0.0.1")
        worker = threading.Thread(target=self.app.serve_forever, args=(0.02,))
        worker.start()
        self.addCleanup(self.app.server_close)
        self.addCleanup(worker.join, 2)
        self.addCleanup(self.app.shutdown)

    def request(self, method, path, data=None, headers=None):
        c = HTTPConnection(*self.app.server_address, timeout=4)
        try:
            c.request(method, path, data, headers or {})
            response = c.getresponse()
            return response.status, response.read()
        finally:
            c.close()

    def test_page_and_source(self):
        page = (ROOT / "web/index.html").read_bytes()
        self.assertEqual(self.request("GET", "/"), (200, page))
        code, data = self.request("GET", "/source.zip")
        self.assertEqual(code, 200)
        with ZipFile(BytesIO(data)) as archive:
            self.assertEqual(archive.read("PocketLTE/web/index.html"), page)
            self.assertEqual(archive.read("PocketLTE/LICENSE"), (ROOT/"LICENSE").read_bytes())
            self.assertIn("PocketLTE/firmware/main/web.c", archive.namelist())
            self.assertFalse(any("/build/" in name or name.endswith((".bin",".key",".env"))
                                 for name in archive.namelist()))

    def test_echo(self):
        marker = b"PLAB000000000001"
        data = marker + b"0"*16
        h = {"X-PocketLTE": "1"}
        self.assertEqual(self.request("POST", "/echo", data, h), (200, marker))
        self.assertEqual(self.request("POST", "/echo", data[:-1], h)[0], 400)
        self.assertEqual(self.request("POST", "/echo", b"x"*32, h)[0], 400)
        self.assertEqual(self.request("POST", "/echo", data)[0], 403)
        self.assertEqual(self.request("GET", "/other")[0], 404)

    @unittest.skipUnless(shutil.which("node"), "optional Node 20+ test")
    def test_page_logic(self):
        subprocess.run(["node", ROOT/"tests/page.cjs", "http://"+self.app.authority],
                       check=True, timeout=40)


if __name__ == "__main__":
    unittest.main()
