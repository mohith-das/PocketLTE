# SPDX-License-Identifier: AGPL-3.0-or-later
"""Local-only test app. No routing, AP setup, forwarding or system changes."""
import argparse
import fcntl
from http.server import BaseHTTPRequestHandler, HTTPServer
from ipaddress import IPv4Address, IPv4Network
from pathlib import Path
import re
import socket
import struct
import time
from source import archive

PRIVATE = tuple(map(IPv4Network, ["10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"]))


def interface(name):
    if name == "lo":
        return "127.0.0.1", IPv4Network("127.0.0.0/8")
    if not re.fullmatch(r"[A-Za-z0-9_.-]{1,15}", name):
        raise ValueError("Invalid interface name")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        def get(request):
            raw = fcntl.ioctl(sock.fileno(), request, struct.pack("256s", name.encode()))
            return str(IPv4Address(raw[20:24]))
        ip, mask = get(0x8915), get(0x891b)  # Linux read-only SIOCGIFADDR / SIOCGIFNETMASK
    network = IPv4Network((ip, mask), strict=False)
    if not any(network.subnet_of(net) for net in PRIVATE):
        raise ValueError("Use a private LAN interface")
    return ip, network


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send(self, code, data=b"", kind="text/plain"):
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(data)

    def allowed(self):
        host = self.server.authority
        return (self.headers.get_all("Host") == [host]
                and self.headers.get_all("Origin", ["http://"+host]) == ["http://"+host]
                and "Transfer-Encoding" not in self.headers)

    def do_GET(self):
        if not self.allowed():
            return self.send(403)
        if self.path == "/":
            return self.send(200, self.server.page, "text/html; charset=utf-8")
        if self.path == "/source.zip":
            return self.send(200, self.server.source, "application/zip")
        self.send(404)

    def do_POST(self):
        if not self.allowed() or self.headers.get_all("X-PocketLTE") != ["1"]:
            return self.send(403)
        if self.path != "/echo" or self.headers.get_all("Content-Length") != ["32"]:
            return self.send(400)
        data = self.rfile.read(32)
        if not re.fullmatch(rb"PLAB[0-9]{12}0{16}", data):
            return self.send(400)
        now = time.monotonic()
        if now - self.server.last < 0.1:
            return self.send(429)
        self.server.last = now
        self.send(200, data[:16])


class App(HTTPServer):
    def __init__(self, name="lo", port=8080):
        ip, self.network = interface(name)
        self.page = Path(__file__).with_name("index.html").read_bytes()
        self.source = archive()
        self.last = -1
        super().__init__((ip, port), Handler)
        self.authority = f"{ip}:{self.server_port}" if self.server_port != 80 else ip

    def verify_request(self, request, address):
        request.settimeout(2)
        return IPv4Address(address[0]) in self.network

    def handle_error(self, request, client_address):
        # A disconnected browser must not write an address or body to a log.
        pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--interface", default="lo", help="lo (default), wlan0 or eth0 on a trusted LAN")
    args = parser.parse_args()
    try:
        with App(args.interface) as app:
            print(f"Open http://{app.authority}/  |  Local HTTP only  |  Ctrl+C stops", flush=True)
            app.serve_forever()
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
