#!/bin/sh
# Builds the device app and assembles two downloads, each to copy into the
# device's applications/ folder:
#   dist/app/   -> dist/al-saheefa-pocketbook.zip  the app and its files
#   dist/debug/ -> dist/al-saheefa-debug.zip       the debug app (optional,
#                                                 only to report a problem)
set -e
cd "$(dirname "$0")/.."
PB_SDK="${PB_SDK:-$HOME/pocketbook-sdk/sdk-6.5/SDK-B288}"

scripts/build-device.sh

rm -rf dist
mkdir -p dist/app/rssreader/fonts/brand dist/app/rssreader/licenses dist/debug
podman run --rm --userns=keep-id -v "$PWD":/src:Z -v "$PB_SDK":/sdk:ro,Z pbrss-build \
    /sdk/usr/bin/arm-obreey-linux-gnueabi-strip -o dist/app/rssreader.app build-arm/rssreader.app
cp packaging/sources-sample.json dist/app/rssreader/
cp assets/cacert.pem dist/app/rssreader/
cp fonts/IBMPlexSansArabic-Regular.ttf fonts/IBMPlexSansArabic-Bold.ttf dist/app/rssreader/fonts/
# The fonts of the app's name (src/brand.c), in a subfolder: not reading fonts.
cp fonts/brand/Literata36pt-Bold.ttf fonts/brand/Rakkas-Regular.ttf dist/app/rssreader/fonts/brand/
# Licenses: files without an extension, so the reader's Library never lists
# them; the app shows them in About & help → Licenses (src/ui_licenses.c).
cp LICENSE dist/app/rssreader/licenses/LICENSE
cp packaging/NOTICES dist/app/rssreader/licenses/NOTICES
cp fonts/OFL.txt dist/app/rssreader/licenses/OFL-IBM-Plex-Sans-Arabic
cp fonts/brand/OFL-Literata.txt dist/app/rssreader/licenses/OFL-Literata
cp fonts/brand/OFL-Rakkas.txt dist/app/rssreader/licenses/OFL-Rakkas
cp packaging/rssreader-debug.app dist/debug/
chmod +x dist/debug/rssreader-debug.app

# Nothing the app installs may show up in the reader's Library, which lists
# files by extension (books, documents, pictures, audio).
library=$(find dist/app dist/debug -type f | grep -i -E '\.(txt|pdf|epub|fb2|fbz|htm|html|xhtml|rtf|doc|docx|odt|djvu|djv|mobi|azw|azw3|prc|chm|cbz|cbr|jpg|jpeg|png|bmp|gif|tif|tiff|mp3|m4a|m4b|ogg|acsm)$' || true)
if [ -n "$library" ]; then
    echo "These files would show up in the reader's Library:" >&2
    echo "$library" >&2
    exit 1
fi

python3 - <<'PY'
import os, zipfile
for folder, name in (("dist/app", "al-saheefa-pocketbook.zip"), ("dist/debug", "al-saheefa-debug.zip")):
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
