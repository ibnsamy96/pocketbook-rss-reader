#!/bin/sh
# Builds the data the README screenshots are made from, out of the made-up
# demo articles in screenshots/demo/ (no real news), one folder per language:
#
#   scripts/make-demo-data.sh <out_dir>     ->  <out_dir>/en, <out_dir>/ar
#
# The demo folder is served on a local port and downloaded with the app's own
# code (refresh_cli). Afterwards the local address is replaced by made-up site
# addresses, so screens that show links don't show 127.0.0.1.
# To change the stories: edit scripts/demo_stories.py and run
# scripts/demo-content.py (and scripts/demo-images.mjs for the pictures).
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:?usage: $0 <out_dir>}
cli="$root/build-host/refresh_cli"
[ -x "$cli" ] || { echo "build first: cmake --build build-host" >&2; exit 1; }
[ ! -e "$out" ] || { echo "$out exists; give a new folder" >&2; exit 1; }

tmp=$(mktemp -d)
srv=
trap '[ -n "$srv" ] && kill $srv 2>/dev/null; rm -rf "$tmp"' EXIT
port=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1]); s.close()')
base="http://127.0.0.1:$port"
cp -r "$root/screenshots/demo" "$tmp/site"
grep -rl 'https://demo.invalid' "$tmp/site" | xargs sed -i "s|https://demo.invalid|$base|g"
python3 -m http.server "$port" --bind 127.0.0.1 --directory "$tmp/site" >/dev/null 2>&1 &
srv=$!
i=0
until python3 -c "import urllib.request; urllib.request.urlopen('$base/feeds/en-circuit-notes.xml')" 2>/dev/null; do
    i=$((i + 1))
    [ $i -gt 50 ] && { echo "server did not start" >&2; exit 1; }
    sleep 0.1
done

python3 -I - "$root" "$out" "$base" <<'PY'
import json, os, sys
root, out, base = sys.argv[1:4]
sys.path.insert(0, os.path.join(root, "scripts"))
from demo_stories import SOURCES
dead = {"en": "Old blog", "ar": "مدونة قديمة"}
for lang in ("en", "ar"):
    d = os.path.join(out, lang)
    os.makedirs(d)
    srcs = [{"name": s[lang][0], "url": f"{base}/feeds/{lang}-{s[lang][1]}.xml"} for s in SOURCES.values()]
    srcs.append({"name": dead[lang], "url": "https://feed.invalid/rss.xml"})
    json.dump({"sources": srcs}, open(os.path.join(d, "sources.json"), "w"), ensure_ascii=False)
    json.dump({"lang": lang}, open(os.path.join(d, "settings.json"), "w"))
PY

for lang in en ar; do
    echo "== $lang"
    "$cli" "$out/$lang" | tail -3
done

# Made-up site addresses instead of the local one.
python3 -I - "$root" "$out" "$base" <<'PY'
import os, re, sys
root, out, base = sys.argv[1:4]
sys.path.insert(0, os.path.join(root, "scripts"))
from demo_stories import SOURCES, STORIES
src_of = {s["id"]: SOURCES[s["source"]] for s in STORIES}
def site(src, lang):
    return f"https://{src[lang][1]}.example"
def swap(text):
    def page(m):
        lang, sid = m.group(1), m.group(2)
        return f"{site(src_of[sid], lang)}/2026/12/{sid}"
    text = re.sub(re.escape(base) + r"/pages/(en|ar)-([a-z-]+)\.html", page, text)
    def feed(m):
        lang, slug = m.group(1), m.group(2)
        return f"https://{slug}.example/{lang}/rss.xml"
    text = re.sub(re.escape(base) + r"/feeds/(en|ar)-([a-z-]+)\.xml", feed, text)
    return text.replace(base + "/img/", "https://media.example/img/").replace(base, "https://media.example")
n = 0
for dp, _, files in os.walk(out):
    for f in files:
        if f.endswith((".json", ".bak", ".rsa")):
            p = os.path.join(dp, f)
            try:
                t = open(p, encoding="utf-8").read()
            except UnicodeDecodeError:
                continue
            if base in t:
                open(p, "w", encoding="utf-8").write(swap(t)); n += 1
print(f"addresses replaced in {n} files")
PY
grep -rl "127.0.0.1" "$out" && { echo "local address left in the data" >&2; exit 1; }
echo "demo data in $out (en, ar)"
