#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The logo, everywhere it is used, from the one drawing below: claw marks that count to five, the fifth in gold. Run it
after changing the drawing, and commit what it writes:

    base/.venv/bin/python tools/make_art.py        (needs Chrome, or CHROME=its path; Pillow is fm1-base's)

art/logo.svg, the web app's logo and icons in platforms/web/src/, and platforms/fm1/logo.h for the FM-1's screen. The other
finalists are in art/finalists/."""
import math
import os
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
GOLD, PAPER = "#ffb040", "#d6d6dc"                                  # src/core/common.h C_ROOT, C_PAPER


def scratch(x0, y0, x1, y1, width, bend):
    """Pointed at both ends, and widest in the middle."""
    dx, dy = x1 - x0, y1 - y0
    long = math.hypot(dx, dy)
    there, back = (f"{(x0 + x1) / 2 - dy / long * w:.0f} {(y0 + y1) / 2 + dx / long * w:.0f}" for w in (bend + width, bend - width))
    return f"M{x0} {y0}Q{there} {x1} {y1}Q{back} {x0} {y0}Z"


def drawing(bold):
    """Bold is for small sizes. The fifth mark's edge is cut out of the four, so any background shows through."""
    four = "".join(scratch(141 + i * 82, 66 + i % 2 * 18, 119 + i * 82, 446 - (i + 1) % 2 * 16, 36 if bold else 21, -9) for i in range(4))
    fifth = [scratch(478, 120, 34, 392, w, 10) for w in ((40, 66) if bold else (24, 40))]
    return (f'<mask id="cut"><path fill="#fff" d="M0 0h512v512H0z"/><path d="{fifth[1]}"/></mask>\n'
            f'<path fill="{PAPER}" mask="url(#cut)" d="{four}"/>\n<path fill="{GOLD}" d="{fifth[0]}"/>\n')


def svg(bold=False, icon=0):
    """icon: over black, this much of its size"""
    note = "<!-- SPDX-License-Identifier: MPL-2.0. Made by tools/make_art.py: claw marks that count to five, the fifth in gold -->"
    inside = drawing(bold)
    if icon:
        inside = f'<path d="M0 0h512v512H0z"/>\n<g transform="translate({256 * (1 - icon):.1f} {256 * (1 - icon):.1f}) scale({icon})">\n{inside}</g>'
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">{note}\n{inside}</svg>\n'


def raster(text, size, folder):
    page, png = Path(folder) / "a.html", Path(folder) / f"{size}.png"
    page.write_text(f'<body style="margin:0;background:#000">{text.replace("<svg ", f"""<svg width="{size}" height="{size}" style="display:block" """, 1)}')
    chrome = os.environ.get("CHROME") or next(p for p in ("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/google-chrome") if os.path.exists(p))
    subprocess.run([chrome, "--headless=new", "--hide-scrollbars", f"--window-size={max(size, 500)},{max(size, 500)}", f"--screenshot={png}", page.as_uri()],
                   check=True, stderr=subprocess.DEVNULL)
    return Image.open(png).convert("RGB").crop((0, 0, size, size))


def table(name, picture):
    """Two pixels a byte: 8 for gold, and 0 .. 7 how much of it, over black."""
    box = picture.convert("L").point(lambda v: 255 * (v > 16)).getbbox()
    picture = picture.crop(box)
    w, h = picture.size
    if w % 2:
        wider = Image.new("RGB", (w + 1, h))
        wider.paste(picture)
        picture, w = wider, w + 1
    data = []
    for y in range(h):
        for x in range(w):
            r, _, b = picture.getpixel((x, y))
            gold = r > 8 and b < r * .7
            data.append((8 if gold else 0) | min(7, round(r / (255 if gold else 214) * 7)))
    pairs = [data[i] << 4 | data[i + 1] for i in range(0, len(data), 2)]
    rows = "\n".join("    " + ",".join(map(str, pairs[i:i + 32])) + "," for i in range(0, len(pairs), 32))
    return f"#define {name}_W {w}\n#define {name}_H {h}\nstatic const uint8_t {name}[{len(pairs)}] = {{\n{rows}\n}};\n"


with tempfile.TemporaryDirectory() as tmp:
    (ROOT / "art").mkdir(exist_ok=True)
    (ROOT / "art/logo.svg").write_text(svg())
    web = ROOT / "platforms/web/src"
    (web / "logo.svg").write_text(svg())
    (web / "icon.svg").write_text(svg(bold=True, icon=1.1))
    for size, part in ((180, .86), (192, .74), (512, .74)):         # Android may cut 192 and 512 to a circle of .8
        raster(svg(bold=size < 512, icon=part), size, tmp).save(web / f"icon-{size}.png", optimize=True)
    (ROOT / "platforms/fm1/logo.h").write_text(
        "/* SPDX-License-Identifier: MPL-2.0 */\n/* The logo, made by tools/make_art.py: two pixels a byte, 8 gold, 0..7 how much of it */\n#pragma once\n#include <stdint.h>\n"
        + table("LOGO_BIG", raster(svg(), 200, tmp)) + table("LOGO_SMALL", raster(svg(bold=True), 72, tmp)))
print("make_art: done")
