#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Every version of the app says and does the same: words, lists and colours are written once, in src/, and the platforms
take them from there. This finds a platform that has its own copy of one."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TEXT = re.compile(r'"((?:[^"\\\n]|\\.)*)"|\'((?:[^\'\\\n]|\\.)*)\'|`((?:[^`\\$]|\\.)*)`')
# the same word for something else: the FM-1's own help, and what its buttons and rows are called
FINE = {"platforms/fm1/app.c": {"chords", "scales", "quiz", "topic", "sound", "level", "octave", "progress"}, "platforms/web/src/study.ts": {"chords", "scales"},
        "platforms/web/src/sound.ts": {"sound"}, "platforms/web/src/worklet.ts": {"sound"}}      # (messages between the two)


def code(path):
    s = path.read_text()
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"(?m)^\s*#include.*$|(?<![:\"'])//.*$", " ", s)


def texts(s):
    return {next(g for g in m if g is not None).strip().lower() for m in TEXT.findall(s) for m in [[g or None for g in m]] if any(m)}


def colours(s):
    return {c.lower() for c in re.findall(r"(?:0x|#)([0-9a-fA-F]{6})(?![0-9a-fA-F])", s)}


shared = [p for p in ROOT.glob("src/*/*.[ch]")]
words = {w for p in shared for w in texts(code(p)) if len(w) > 3 and re.search("[a-z]{4}", w)}
paint = {c for c in colours(code(ROOT / "src/core/common.h")) | colours(code(ROOT / "src/core/common.c"))}
fails = 0
files = [ROOT / "platforms/fm1/app.c", ROOT / "platforms/web/core.c", *sorted((ROOT / "platforms/web/src").glob("*.ts")),
         ROOT / "platforms/web/src/style.css"]
for path in files:
    name, s = str(path.relative_to(ROOT)), code(path).split("#ifdef PLAT_HOST")[0]
    s = re.sub(r"field\(\"\w+\"|words\(\"\w+\"|color\(\"\w+\"|key_\(\"\w+\"|EXPORT\(\w+\)|\\\"\w+\\\":?", " ", s)      # the names of the JSON's fields
    s = re.sub(r"\$(?:<\w+>)?\(\"[\w-]+\"\)|(?:make|svg)\(\"\w+\"(?:, \"[\w -]*\")?|classList\.\w+\(\"\w+\"|dataset\[\"\w+\"\]", " ", s)   # and of the page's elements
    for w in [] if path.suffix == ".css" else sorted(texts(s) & words - FINE.get(name, set())):
        fails += 1
        print(f'FAIL {name}: "{w}" is in src/ already: take it from there')
    for c in sorted(colours(s) & paint):
        fails += 1
        print(f"FAIL {name}: the colour {c} is in src/core/common.h already")
if len(words) < 150 or len(paint) < 10:
    fails += 1
    print("FAIL the shared words weren't found")
print(f"one source: {len(words)} texts, {len(paint)} colours, {fails} copies")
sys.exit(fails > 0)
