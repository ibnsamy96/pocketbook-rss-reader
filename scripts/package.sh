#!/bin/sh
# Builds the device app and assembles two downloads, each to copy into the
# device's applications/ folder:
#   dist/app/   -> dist/rssreader-pocketbook.zip  the app and its files
#   dist/debug/ -> dist/rssreader-debug.zip       the debug app (optional,
#                                                 only to report a problem)
set -e
cd "$(dirname "$0")/.."
PB_SDK="${PB_SDK:-$HOME/pocketbook-sdk/sdk-6.5/SDK-B288}"

scripts/build-device.sh

rm -rf dist
mkdir -p dist/app/rssreader/fonts dist/debug
podman run --rm --userns=keep-id -v "$PWD":/src:Z -v "$PB_SDK":/sdk:ro,Z pbrss-build \
    /sdk/usr/bin/arm-obreey-linux-gnueabi-strip -o dist/app/rssreader.app build-arm/rssreader.app
cp packaging/sources-sample.json dist/app/rssreader/
cp assets/cacert.pem dist/app/rssreader/
cp packaging/NOTICES dist/app/rssreader/NOTICES
cp fonts/IBMPlexSansArabic-Regular.ttf fonts/IBMPlexSansArabic-Bold.ttf fonts/OFL.txt dist/app/rssreader/fonts/
cp packaging/rssreader-debug.app dist/debug/
chmod +x dist/debug/rssreader-debug.app

python3 - <<'PY'
import os, zipfile
for folder, name in (("dist/app", "rssreader-pocketbook.zip"), ("dist/debug", "rssreader-debug.zip")):
    with zipfile.ZipFile(os.path.join("dist", name), "w", zipfile.ZIP_DEFLATED) as z:
        for root, _, files in os.walk(folder):
            for f in sorted(files):
                p = os.path.join(root, f)
                info = zipfile.ZipInfo.from_file(p, os.path.relpath(p, folder))
                with open(p, "rb") as fh:
                    z.writestr(info, fh.read(), zipfile.ZIP_DEFLATED)
PY
echo "Packaged:"
find dist -type f | sort
