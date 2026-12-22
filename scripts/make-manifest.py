#!/usr/bin/env python3
"""Writes update.json for a release (see docs/releasing.md).

    make-manifest.py <dist-dir> <version> [notes-file]

Every file under <dist-dir> except the zip and update.json is listed. Each one
is uploaded to the release under its file name (the "asset"), so names must be
unique; "path" is where the app puts it, relative to the applications folder.
Prints the asset files, one per line, for the release script.
"""
import hashlib
import json
import os
import re
import sys


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    dist, version = sys.argv[1], sys.argv[2]
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.exit("bad version: " + version)
    notes = ""
    if len(sys.argv) > 3 and sys.argv[3]:
        with open(sys.argv[3], encoding="utf-8") as f:
            notes = f.read().strip()

    files, seen = [], {}
    for root, _, names in os.walk(dist):
        for name in sorted(names):
            full = os.path.join(root, name)
            rel = os.path.relpath(full, dist).replace(os.sep, "/")
            if rel.endswith(".zip") or rel == "update.json":
                continue
            if name in seen:
                sys.exit(f"two files named {name}: {seen[name]} and {rel}")
            seen[name] = rel
            if not (rel in ("rssreader.app", "rssreader-debug.app") or rel.startswith("rssreader/")):
                sys.exit("unexpected file in dist: " + rel)
            with open(full, "rb") as f:
                data = f.read()
            files.append({"asset": name, "path": rel, "size": len(data),
                          "sha256": hashlib.sha256(data).hexdigest(), "_full": full})
    if not any(f["path"] == "rssreader.app" for f in files):
        sys.exit("rssreader.app missing from " + dist)
    files.sort(key=lambda f: f["path"])

    manifest = {"version": version, "notes": notes,
                "files": [{k: v for k, v in f.items() if not k.startswith("_")} for f in files]}
    with open(os.path.join(dist, "update.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
        f.write("\n")
    for f in files:
        print(f["_full"])


if __name__ == "__main__":
    main()
