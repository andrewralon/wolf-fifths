#!/bin/sh
# The pictures on the website's front page and in README.md, from the simulator and the web app as they are now, and the
# one shown where the link is shared. Run it after a change to the screens, look at them, and commit them.
#   tools/make_pictures.sh SITE         (a site from tools/build_site.sh; needs Chrome)
set -eu
cd "$(dirname "$0")/.."
[ -f "${1:-}/app/main.js" ] || { echo "usage: tools/make_pictures.sh SITE"; exit 2; }
P=platforms/fm1/site/pictures TMP=$(mktemp -d)
trap 'rm -r "$TMP"' EXIT
base/tools/build.py platforms/fm1 --host > "$TMP/build.log" 2>&1 || { cat "$TMP/build.log"; exit 1; }
platforms/fm1/build/host/wolf-fifths_host platforms/fm1/site/pictures.txt "$TMP" > "$TMP/run.log" || { grep FAIL "$TMP/run.log"; exit 1; }
base/.toolchain/node/bin/node platforms/web/tests/browser_test.mjs "$1" "$TMP" front > "$TMP/web.log" || { cat "$TMP/web.log"; exit 1; }
base/.venv/bin/python tools/make_social.py "$TMP" "$P"
ls -l $P
