#!/bin/sh
# Regenerates the README screenshots (screenshots/*.png) with ui_shots.
#
#   scripts/update-screenshots.sh <data_dir> [fonts_dir]
#
# data_dir: an app data folder with downloaded articles, made with
#   build-host/refresh_cli <data_dir>   (see docs/building.md).
#   It is copied first, because ui_shots changes it.
# fonts_dir: stands in for the reader's own fonts
#   (default /usr/share/fonts/truetype/dejavu).
# screenshots/map.txt lists which ui_shots image becomes which README file.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
data=${1:?usage: $0 <data_dir> [fonts_dir]}
fonts=${2:-/usr/share/fonts/truetype/dejavu}
shots="$root/build-host/ui_shots"
[ -x "$shots" ] || { echo "build first: cmake --build build-host" >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -r "$data" "$tmp/data"
mkdir "$tmp/out"
"$shots" "$fonts" "$tmp/data" "$tmp/out" >/dev/null 2>"$tmp/log"
if grep FAIL "$tmp/log"; then
    echo "ui_shots reported failures; screenshots not changed" >&2
    exit 1
fi
grep -v '^#' "$root/screenshots/map.txt" | while read -r dst src; do
    [ -n "$dst" ] || continue
    if [ -f "$tmp/out/$src.png" ]; then # sheets without a language (tags.png)
        cp "$tmp/out/$src.png" "$root/screenshots/$dst.png"
        continue
    fi
    lang=${src%%_*}
    name=${src#*_}
    # ui_shots names its images <lang>_<number>_<name>.png
    file=$(ls "$tmp/out/${lang}"_*_"${name}.png" 2>/dev/null | grep -E "/${lang}_[0-9]+_${name}\.png$" | head -1)
    [ -n "$file" ] || { echo "no ui_shots image for $src" >&2; exit 1; }
    cp "$file" "$root/screenshots/$dst.png"
done
echo "screenshots updated from $(grep -vc '^#' "$root/screenshots/map.txt") ui_shots images"
