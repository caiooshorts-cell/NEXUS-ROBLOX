#!/usr/bin/env python3
"""Generate a simple 512x512 RGB icon0.png using only Python stdlib."""
import struct
import zlib
from pathlib import Path

W = H = 512
rows = bytearray()
for y in range(H):
    rows.append(0)
    for x in range(W):
        color = (12, 18, 35)
        if 38 <= x < 474 and 38 <= y < 474:
            color = (0, 132, 128)
        # stylized N glyph
        if (125 <= x < 190 and 125 <= y < 390) or (322 <= x < 387 and 125 <= y < 390):
            color = (245, 248, 255)
        if 165 <= x < 350 and 125 <= y < 190:
            color = (245, 248, 255)
        if 280 <= x < 345 and 125 <= y < 390:
            color = (245, 248, 255)
        rows.extend(color)

def chunk(kind, data):
    return (struct.pack(">I", len(data)) + kind + data +
            struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff))

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">2I5B", W, H, 8, 2, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
png += chunk(b"IEND", b"")
out = Path("sce_sys/icon0.png")
out.parent.mkdir(parents=True, exist_ok=True)
out.write_bytes(png)
print(f"Generated {out}")
