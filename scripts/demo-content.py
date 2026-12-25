#!/usr/bin/env python3
"""Writes the demo feeds and article pages (screenshots/demo/) from
scripts/demo_stories.py. The feeds use BASE as the site address; make-demo-data.sh
serves the folder locally and swaps BASE for the local address."""
import html, os, sys
sys.path.insert(0, os.path.dirname(__file__))
from demo_stories import SOURCES, STORIES

BASE = "https://demo.invalid"
out = os.path.join(os.path.dirname(__file__), "..", "screenshots", "demo")
for d in ("feeds", "pages"):
    os.makedirs(os.path.join(out, d), exist_ok=True)

def esc(s):
    return html.escape(s, quote=True)

for lang in ("en", "ar"):
    for key, src in SOURCES.items():
        name, slug = src[lang]
        items = []
        for s in STORIES:
            if s["source"] != key:
                continue
            t = s[lang]
            page = f"pages/{lang}-{s['id']}.html"
            img = f"{BASE}/img/{s['img']}.jpg"
            items.append(f"""  <item>
    <title>{esc(t['title'])}</title>
    <link>{BASE}/{page}</link>
    <guid isPermaLink="false">{lang}-{s['id']}</guid>
    <pubDate>{s['date']}</pubDate>
    <description>{esc(t['summary'])}</description>
    <media:content url="{img}" medium="image" width="800" height="500"/>
  </item>""")
            inline = dict(s.get("inline", []))
            paras = []
            for i, p in enumerate(t["body"]):
                paras.append(f"    <p>{esc(p)}</p>")
                if i in inline:
                    paras.append(f'    <figure><img src="{BASE}/img/{inline[i]}.jpg" width="800" height="500" alt=""></figure>')
            body = "\n".join(paras)
            d = "rtl" if lang == "ar" else "ltr"
            with open(os.path.join(out, page), "w") as f:
                f.write(f"""<!DOCTYPE html>
<html lang="{lang}" dir="{d}">
<head>
<meta charset="utf-8">
<title>{esc(t['title'])} | {esc(name)}</title>
<meta property="og:image" content="{img}">
<meta name="description" content="{esc(t['summary'])}">
</head>
<body>
<header><a href="{BASE}/">{esc(name)}</a></header>
<main>
  <article>
    <h1>{esc(t['title'])}</h1>
{body}
  </article>
</main>
</body>
</html>
""")
        with open(os.path.join(out, "feeds", f"{lang}-{slug}.xml"), "w") as f:
            f.write(f"""<?xml version="1.0" encoding="UTF-8"?>
<rss version="2.0" xmlns:media="http://search.yahoo.com/mrss/">
<channel>
  <title>{esc(name)}</title>
  <link>{BASE}/</link>
  <language>{lang}</language>
{chr(10).join(items)}
</channel>
</rss>
""")
print("demo feeds and pages written to", os.path.normpath(out))
