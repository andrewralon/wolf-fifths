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
cp $W/src/index.html $W/src/style.css $W/build/app/
echo "build_web: $W/build/app"
