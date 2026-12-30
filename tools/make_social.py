#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""For tools/make_pictures.sh: make_social.py FROM TO. Packs the pictures small, and draws social.png, 1280 x 640: what is
shown where the link is shared, and on GitHub (Settings, Social preview: that one is uploaded by hand, from its copy, art/github-social.png)."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
source, to = Path(sys.argv[1]), Path(sys.argv[2])
to.mkdir(exist_ok=True)


def pack(picture, name):
    picture.convert("RGB").quantize(128, dither=Image.Dither.NONE).save(to / name, optimize=True)


for shot in sorted(source.glob("fm1-*.png")):
    pack(Image.open(shot), shot.name)
for name in ("learn", "circle"):
    pack(Image.open(source / f"{name}.png").resize((520, 1013), Image.Resampling.LANCZOS), f"web-{name}.png")

screens = "".join(f'<img class="screen" src="{(source / f"fm1-{n}.png").as_uri()}">' for n in ("learn", "circle", "won"))
page = source / "social.html"
page.write_text(f"""<!doctype html><link rel="stylesheet" href="{(ROOT / 'base/web/fonts/fonts.css').as_uri()}"><style>
body {{ margin: 0; width: 1280px; height: 640px; background: #000; color: #fff; font: 600 38px/1.25 "Barlow Semi Condensed"; display: flex; flex-direction: column;
  align-items: center; justify-content: center; gap: 34px; }}
h1 {{ margin: 0; font-size: 104px; line-height: 1; color: #ffb040; display: flex; align-items: center; gap: 30px; }} h1 img {{ width: 170px; }} p {{ margin: 0; }}
.screen {{ width: 270px; height: 270px; border-radius: 14px; border: 3px solid #383c4a; margin: 0 14px; }}</style>
<h1><img src="{(ROOT / 'art/logo.svg').as_uri()}">Wolf Fifths</h1><p>Chords, scales, keys and the circle of fifths: play them, hear them, know them</p><div>{screens}</div>""")
chrome = os.environ.get("CHROME") or next(p for p in ("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/google-chrome") if os.path.exists(p))
subprocess.run([chrome, "--headless=new", "--hide-scrollbars", "--allow-file-access-from-files", "--window-size=1280,640", f"--screenshot={source / 'social-raw.png'}", page.as_uri()],
               check=True, stderr=subprocess.DEVNULL)
pack(Image.open(source / "social-raw.png").crop((0, 0, 1280, 640)), "social.png")
shutil.copyfile(to / "social.png", ROOT / "art/github-social.png")
