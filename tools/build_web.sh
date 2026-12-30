#!/bin/sh
# The web app, into platforms/web/build/app: the C core as WebAssembly, the TypeScript checked and compiled, the page.
# Needs tools/setup_web.sh, and base/tools/setup_toolchain.sh (zig, node).
set -eu
cd "$(dirname "$0")/.."
W=platforms/web TC=$PWD/base/.toolchain
rm -rf $W/build/app && mkdir -p $W/build/app
ZIG_GLOBAL_CACHE_DIR=$TC/zig-cache ZIG_LOCAL_CACHE_DIR=$PWD/$W/build/zig-cache $TC/zig/zig cc -target wasm32-wasi \
    -mexec-model=reactor -O2 -ffp-contract=off -std=gnu99 -Wall -Wextra -Werror -Wno-unused-function -g0 -Wl,--strip-all \
    -Ibase/include -Isrc/core -Isrc/synth -o $W/build/app/core.wasm $W/core.c -lm
$TC/node/bin/node .tools/typescript/bin/tsc -p $W
cp $W/src/index.html $W/src/style.css $W/src/manifest.webmanifest $W/src/icon.svg $W/src/logo.svg $W/src/icon-*.png $W/build/app/
# what the service worker keeps: every file of the app and its fonts, under a version made from what is in them
FILES="./ $(cd $W/build/app && ls | grep -v -e '^sw.js$' -e '^index.html$' | tr '\n' ' ')$(cd base/web && ls fonts/*.css fonts/*.woff2 | sed 's|^|../|' | tr '\n' ' ')"
VERSION=$(cat $W/build/app/* base/web/fonts/*.css base/web/fonts/*.woff2 | openssl dgst -sha256 -r | cut -c1-12)
sed -e "s|@VERSION@|$VERSION|" -e "s|@FILES@|${FILES% }|" $W/build/app/sw.js > $W/build/sw.js
mv $W/build/sw.js $W/build/app/sw.js
echo "build_web: $W/build/app"
