#!/bin/sh
# The TypeScript compiler for the web app, pinned: one archive with no dependencies, checked, into .tools/. The rest
# (Zig, Node) is fm1-base's: base/tools/setup_toolchain.sh.
set -eu
cd "$(dirname "$0")/.."
V=5.9.3
SHA512=jl1vZzPDinLr9eUt3J/t7V6FgNEw9QjvBPdysz9KfQDD41fQrC2Y4vKQdiaUpFT4bXlb1RHhLpp8wtm6M5TgSw==
[ "$(cat .tools/typescript/.pin 2>/dev/null)" != "$SHA512" ] || { echo "setup_web: TypeScript $V is there"; exit 0; }
rm -rf .tools/typescript.new && mkdir -p .tools/typescript.new
curl --proto '=https' --tlsv1.2 -fsSL --retry 3 -o .tools/typescript.tgz "https://registry.npmjs.org/typescript/-/typescript-$V.tgz"
GOT=$(openssl dgst -sha512 -binary .tools/typescript.tgz | openssl base64 -A)
[ "$GOT" = "$SHA512" ] || { rm -f .tools/typescript.tgz; echo "setup_web: TypeScript's hash is $GOT, pinned $SHA512"; exit 1; }
tar -xzf .tools/typescript.tgz -C .tools/typescript.new --strip-components 1
echo "$SHA512" > .tools/typescript.new/.pin
rm -rf .tools/typescript .tools/typescript.tgz && mv .tools/typescript.new .tools/typescript
echo "setup_web: TypeScript $V"
