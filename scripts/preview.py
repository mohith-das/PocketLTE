# SPDX-License-Identifier: AGPL-3.0-or-later
"""Arrange host screenshots at native scale, without resampling or editing pixels."""
from pathlib import Path
import struct
import zlib

def chunk(kind, data):
    return (struct.pack(">I", len(data)) + kind + data
            + struct.pack(">I", zlib.crc32(kind + data)))

names = "home search meter hold stale move compare study phone details replay blocked".split()
frames = []
for name in names:
    data = Path("build", name + ".ppm").read_bytes()
    assert data.startswith(b"P6\n240 135\n255\n")
    pixels = data.split(b"\n", 3)[3]
    assert len(pixels) == 240 * 135 * 3
    frames.append(pixels)
gap = b"\xed\xef\xe9" * 8
w, h = 3*240+4*8, 4*135+5*8
spacer = (b"\0" + b"\xed\xef\xe9"*w)*8
raw = bytearray(spacer)
for row in range(4):
    for y in range(135):
        raw += b"\0" + gap
        for image in frames[3*row:3*row+3]:
            raw += image[y*720:(y+1)*720] + gap
    raw += spacer
assert len(raw) == (1+3*w)*h
Path("build/preview.png").write_bytes(b"\x89PNG\r\n\x1a\n" +
    chunk(b"IHDR", struct.pack(">IIBBBBB",w,h,8,2,0,0,0)) +
    chunk(b"IDAT",zlib.compress(raw)) + chunk(b"IEND",b""))
