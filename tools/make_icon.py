#!/usr/bin/env python3
"""Generate an original 512x512 RGB icon for NEXUS STREMIO."""
import struct
import zlib
from pathlib import Path

W = H = 512
rows = bytearray()

def pixel(x, y):
    base = (16, 63, 75) if (x - 256) ** 2 + (y - 256) ** 2 < 218 ** 2 else (7, 16, 30)
    # Simple geometric play mark.
    if 190 <= x <= 332 and 150 <= y <= 362:
        rel = y - 150
        half = int(rel * 0.68)
        if 190 <= x <= 190 + half:
            base = (244, 250, 252)
    if 140 <= x <= 158 and 168 <= y <= 344:
        base = (57, 224, 193)
    return base

for y in range(H):
    rows.append(0)
    for x in range(W):
        rows.extend(pixel(x, y))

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
