#!/bin/sh
# Downloads third-party sources that are not vendored in the repo.
# HarfBuzz is compiled into the device build (the SDK does not ship it).
set -e
cd "$(dirname "$0")/.."
HB_VER=12.3.2
HB_SHA=6f6db164359a2da5a84ef826615b448b33e6306067ad829d85d5b0bf936f1bb8
DEST=third_party/harfbuzz

if [ -f "$DEST/src/harfbuzz.cc" ]; then
    echo "harfbuzz $HB_VER already present"
    exit 0
fi
mkdir -p third_party
tmp=$(mktemp -d)
curl -fsSL -o "$tmp/hb.tar.xz" "https://github.com/harfbuzz/harfbuzz/releases/download/$HB_VER/harfbuzz-$HB_VER.tar.xz"
echo "$HB_SHA  $tmp/hb.tar.xz" | sha256sum -c -
tar -xJf "$tmp/hb.tar.xz" -C "$tmp"
rm -rf "$DEST"
mv "$tmp/harfbuzz-$HB_VER" "$DEST"
rm -rf "$tmp"
echo "harfbuzz $HB_VER ready in $DEST"
