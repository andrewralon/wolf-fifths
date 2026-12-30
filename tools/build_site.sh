#!/bin/sh
# The website, from a browser build (base/tools/build.py platforms/fm1 --web) and the web app (tools/build_web.sh): a
# first page, the web app in app/, the simulated FM-1 in play/, and the licences and sources of everything it serves.
#   tools/build_site.sh OUTDIR        (a new folder)
set -eu
cd "$(dirname "$0")/.."
[ $# -eq 1 ] || { echo "usage: tools/build_site.sh OUTDIR"; exit 2; }
OUT=$1 EMU=platforms/fm1/build/emu WEB=platforms/web/build/app TC=base/.toolchain
[ -f $EMU/app.wasm ] || { echo "build_site: no browser build in $EMU"; exit 1; }
[ -f $WEB/main.js ] || { echo "build_site: no web app in $WEB"; exit 1; }
[ ! -e "$OUT" ] || { echo "build_site: $OUT is already there"; exit 1; }
mkdir -p "$OUT/licences"
cp -R $EMU "$OUT/play"
cp -R $WEB "$OUT/app"
# fm1-base's page has the firmware's file name as its title, and no icon: the real name, a way back to the first page, and the web app's icons
P="$OUT/play/index.html"
sed -e 's|<h1>WOLF-FIFTHS</h1>|<h1><a href="../" style="color:inherit;text-decoration:none">Wolf Fifths</a></h1>|' \
    -e 's|</title>|</title><link rel="icon" href="../app/icon.svg" type="image/svg+xml"><link rel="apple-touch-icon" href="../app/icon-180.png">|' \
    -e 's|WOLF-FIFTHS|Wolf Fifths|g' $EMU/index.html > "$P"
grep -q '<h1><a href="../"' "$P" && grep -q '</title><link rel="icon"' "$P" || { echo "build_site: fm1-base's page has another title now"; exit 1; }
cp -R platforms/fm1/site/pictures "$OUT/pictures"        # (tools/make_pictures.sh)
cp -R base/web/fonts "$OUT/fonts"                   # (the page in play/ asks for ../fonts/)
cp LICENSE "$OUT/licences/MPL-2.0.txt"
cp $TC/fm1-reader/LICENSE "$OUT/licences/fm1-reader-MIT.txt"
cp $TC/zig/LICENSE "$OUT/licences/zig-MIT.txt"
cp $TC/zig/lib/libc/musl/COPYRIGHT "$OUT/licences/musl.txt"
W=$TC/zig/lib/libc/wasi
cat $W/LICENSE $W/LICENSE-MIT $W/LICENSE-APACHE-LLVM $W/LICENSE-APACHE > "$OUT/licences/wasi-libc.txt"
ESPEAK=$(sed -n 's/.*commit `\([0-9a-f]\{40\}\)`.*/\1/p' "$OUT/play/reader/espeak/README.md")
[ -n "$ESPEAK" ] || { echo "build_site: no eSpeak NG commit in its README.md"; exit 1; }
sed -e "s/@COMMIT@/$(git rev-parse HEAD)/" -e "s/@BASE@/$(git -C base rev-parse HEAD)/" -e "s/@ESPEAK@/$ESPEAK/" \
    -e "s/@READER@/$(git -C $TC/fm1-reader rev-parse HEAD)/" platforms/fm1/site/index.html > "$OUT/index.html"
echo "build_site: $OUT"
