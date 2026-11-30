#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

COLS, ROWS = 16, 6
CELL_W, CELL_H = 24, 32
WIDTH, HEIGHT = COLS * CELL_W, ROWS * CELL_H
font_path = Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
if not font_path.exists():
    raise SystemExit("DejaVuSans.ttf não encontrado")
font = ImageFont.truetype(str(font_path), 23)
image = Image.new("RGBA", (WIDTH, HEIGHT), (255, 255, 255, 0))
draw = ImageDraw.Draw(image)
for code in range(32, 127):
    index = code - 32
    x = (index % COLS) * CELL_W
    y = (index // COLS) * CELL_H
    glyph = chr(code)
    box = draw.textbbox((0, 0), glyph, font=font)
    gw, gh = box[2] - box[0], box[3] - box[1]
    gx = x + (CELL_W - gw) // 2 - box[0]
    gy = y + (CELL_H - gh) // 2 - box[1]
    draw.text((gx, gy), glyph, font=font, fill=(255, 255, 255, 255))
raw = image.tobytes()
out = ["#ifndef NEXUS_FONT_ATLAS_H", "#define NEXUS_FONT_ATLAS_H",
       f"#define FONT_ATLAS_WIDTH {WIDTH}", f"#define FONT_ATLAS_HEIGHT {HEIGHT}",
       "static const unsigned char font_atlas_rgba[] = {"]
for i in range(0, len(raw), 24):
    out.append("    " + ",".join(str(v) for v in raw[i:i+24]) + ",")
out.extend(["};", "#endif", ""])
Path("src/font_atlas.h").write_text("\n".join(out))
print(f"Generated antialiased font atlas: {WIDTH}x{HEIGHT}")
