#!/bin/sh
# Builds the device app and assembles dist/ (copy its contents to the
# device's applications/ folder) plus dist/rssreader-pocketbook.zip.
set -e
cd "$(dirname "$0")/.."
PB_SDK="${PB_SDK:-$HOME/pocketbook-sdk/sdk-6.5/SDK-B288}"

scripts/build-device.sh

rm -rf dist
mkdir -p dist/rssreader/fonts
podman run --rm --userns=keep-id -v "$PWD":/src:Z -v "$PB_SDK":/sdk:ro,Z pbrss-build \
    /sdk/usr/bin/arm-obreey-linux-gnueabi-strip -o dist/rssreader.app build-arm/rssreader.app
cp packaging/rssreader-debug.app dist/
chmod +x dist/rssreader-debug.app
cp packaging/sources-sample.json dist/rssreader/
cp assets/cacert.pem dist/rssreader/
cp packaging/NOTICES dist/rssreader/NOTICES
cp fonts/IBMPlexSansArabic-Regular.ttf fonts/IBMPlexSansArabic-Bold.ttf fonts/OFL.txt dist/rssreader/fonts/

python3 - <<'PY'
import os, zipfile
with zipfile.ZipFile("dist/rssreader-pocketbook.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for root, _, files in os.walk("dist"):
        for f in sorted(files):
            p = os.path.join(root, f)
            if p.endswith(".zip"):
                continue
            info = zipfile.ZipInfo.from_file(p, os.path.relpath(p, "dist"))
            with open(p, "rb") as fh:
                z.writestr(info, fh.read(), zipfile.ZIP_DEFLATED)
PY
echo "Packaged:"
find dist -type f | sort
