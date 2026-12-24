#!/usr/bin/env python3
"""Writes update.json for a release (see docs/releasing.md).

    make-manifest.py <dist-dir> <version> <notes-file or ""> <assets-dir>

Every file under <dist-dir> except the zip and update.json is listed. Each one
is copied into <assets-dir> under its asset name, the name it gets in the
release; "path" is where the app puts it, relative to the applications folder.
GitHub refuses some extensions (".app"), so "x.app" is uploaded as "x-app.bin".
Asset names must be unique. "remove" lists the paths in
packaging/removed-files.txt: files older versions installed that the app no
longer ships, which the updater deletes. Prints the asset files, one per line, for the
release script.
"""
import hashlib
import json
import os
import re
import shutil
import sys


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    dist, version = sys.argv[1], sys.argv[2]
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.exit("bad version: " + version)
    notes = ""
    out = sys.argv[4]
    if sys.argv[3]:
        with open(sys.argv[3], encoding="utf-8") as f:
            notes = f.read().strip()

    files, seen = [], {}
    # dist/app holds the app; dist/debug the debug app, which is optional:
    # the updater updates it only where it is already installed.
    for part, optional in (("app", False), ("debug", True)):
      top = os.path.join(dist, part)
      if not os.path.isdir(top):
          sys.exit("missing " + top)
      for root, _, names in os.walk(top):
        for name in sorted(names):
            full = os.path.join(root, name)
            rel = os.path.relpath(full, top).replace(os.sep, "/")
            asset = name[:-4] + "-app.bin" if name.endswith(".app") else name
            if asset in seen:
                sys.exit(f"two files uploaded as {asset}: {seen[asset]} and {rel}")
            seen[asset] = rel
            if not (rel in ("rssreader.app", "rssreader-debug.app") or rel.startswith("rssreader/")):
                sys.exit("unexpected file in dist: " + rel)
            with open(full, "rb") as f:
                data = f.read()
            entry = {"asset": asset, "path": rel, "size": len(data),
                     "sha256": hashlib.sha256(data).hexdigest(), "_full": full}
            if optional:
                entry["optional"] = True
            files.append(entry)
    if not any(f["path"] == "rssreader.app" for f in files):
        sys.exit("rssreader.app missing from " + dist)
    files.sort(key=lambda f: f["path"])

    removed_list = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "packaging", "removed-files.txt")
    remove = []
    with open(removed_list, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name = line.rstrip("/")
            if not (name in ("rssreader.app", "rssreader-debug.app") or name.startswith("rssreader/")) or ".." in name:
                sys.exit("bad path in removed-files.txt: " + line)
            if any(f["path"] == line for f in files):
                sys.exit("removed-files.txt lists a shipped file: " + line)
            remove.append(line)

    manifest = {"version": version, "notes": notes,
                "files": [{k: v for k, v in f.items() if not k.startswith("_")} for f in files],
                "remove": remove}
    with open(os.path.join(dist, "update.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
        f.write("\n")
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    for f in files:
        dst = os.path.join(out, f["asset"])
        shutil.copyfile(f["_full"], dst)
        print(dst)


if __name__ == "__main__":
    main()
