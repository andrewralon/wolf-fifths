#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The logo, everywhere it is used, from the one drawing below: a wolf's paw whose toes are piano keys, C and G lit, a
fifth. Run it after changing the drawing, and commit what it writes:

    base/.venv/bin/python tools/make_art.py        (needs Chrome, or CHROME=its path; Pillow is fm1-base's)

art/logo.svg, the web app's icons in platforms/web/src/, and platforms/fm1/paw.h for the FM-1's screen."""
import os
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
GOLD, PAPER = "#ffb040", "#d6d6dc"                                  # src/core/common.h C_ROOT, C_PAPER
PAD = ("M256 322C300 322 318 356 348 382C382 412 376 468 326 470C300 471 282 460 256 460C230 460 212 471 186 470"
       "C136 468 130 412 164 382C194 356 212 322 256 322Z")
TOES = ((72, 204, 156, GOLD, -14), (173, 112, 188, PAPER, -4), (271, 112, 188, PAPER, 4), (372, 204, 156, GOLD, 14))


def drawing():
    out = ""
    for x, y, h, colour, turn in TOES:
        side = 1 if x < 256 else -1                                 # the claws curve in, each pair a mirror image
        c = x + 34
        claw = f"M{c - 19 * side} {y - 7}Q{c - 20 * side} {y - 32} {c + 14 * side} {y - 50}Q{c + 16 * side} {y - 28} {c + 19 * side} {y - 7}Z"
        out += (f'<g fill="{colour}" transform="rotate({turn} {c} {y + h // 2})"><path fill="{PAPER}" d="{claw}"/>'
                f'<rect x="{x}" y="{y}" width="68" height="{h}" rx="15"/></g>\n')
    return out + f'<path fill="{PAPER}" d="{PAD}"/>\n'


def svg(background):
    note = "<!-- SPDX-License-Identifier: MPL-2.0. Made by tools/make_art.py: a paw whose toes are piano keys, C and G lit -->"
    inside = f'<path d="M0 0h512v512H0z"/>\n<g transform="translate(18 12) scale(.93)">\n{drawing()}</g>' if background else drawing()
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
    (ROOT / "art/logo.svg").write_text(svg(False))
    web = ROOT / "platforms/web/src"
    (web / "icon.svg").write_text(svg(True))
    (web / "logo.svg").write_text(svg(False))
    for size in (180, 192, 512):
        raster(svg(True), size, tmp).save(web / f"icon-{size}.png", optimize=True)
    (ROOT / "platforms/fm1/paw.h").write_text(
        "/* SPDX-License-Identifier: MPL-2.0 */\n/* The logo, made by tools/make_art.py: two pixels a byte, 8 gold, 0..7 how much of it */\n#pragma once\n#include <stdint.h>\n"
        + table("PAW_BIG", raster(svg(False), 176, tmp)) + table("PAW_SMALL", raster(svg(False), 62, tmp)))
print("make_art: done")
