#!/usr/bin/env python3
"""Creates a black-and-white pattern: full sheet as PGM (for mkraster) and printable area as PNG (for gen_prn.py).

Usage: make_pattern.py paper dpi sheet.pgm area.png
"""
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import geometria  # noqa: E402

papier, dpi, pgm, png = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
w, h, L, E = geometria.raster(papier, dpi)
pw, ph = geometria.PAPIERY_600[papier]['strona_px']
if dpi == 300:
    pw, ph = pw // 2, ph // 2
ox, oy = (pw - w) // 2, (ph - h) // 2

page = Image.new('L', (pw, ph), 255)
d = ImageDraw.Draw(page)
d.rectangle((ox + 5, oy + 5, ox + w - 6, oy + h - 6), outline=0, width=3)
for i in range(0, min(w, h), 97):
    d.line((ox, oy + i, ox + i, oy), fill=0, width=2)
d.ellipse((ox + w // 4, oy + h // 4, ox + 3 * w // 4, oy + 3 * h // 4), outline=0, width=9)
d.rectangle((ox + w // 3, oy + h // 3, ox + w // 2, oy + h // 2), fill=0)
d.text((ox + 50, oy + 50), 'KX-FLM651 C filter', fill=0)
page = page.point(lambda v: 0 if v < 128 else 255)
page.save(pgm)
page.crop((ox, oy, ox + w, oy + h)).save(png)
