# Releases and in-app updates

## Versions

`VERSION` holds the current version (`X.Y.Z`). CMake reads it, so the app shows it in
Settings and `rssreader.app --version` prints it. Each release is tagged `vX.Y.Z`,
and `CHANGELOG.md` lists what changed.

## "What's new"

`src/whatsnew.c` holds, newest first, each version's bullets in English and Arabic.
The first time the app opens after an update (the saved `last_version` is older than
`APP_VERSION`), it shows the bullets of every version in between, once. Add the new
version there before releasing, and write `notes.txt` from the same English text.
On a fresh install the app shows the guide instead (`src/ui_guide.c`).

## Making a release

```sh
scripts/release.sh 1.2.0 notes.txt
```

`notes.txt` holds short English bullets. They appear on GitHub and in the reader's
"update available" dialog. Without a notes file, the commit subjects since the last
tag are used. The script:

1. **Checks** that you are on `main`, the tree is clean, origin is SSH, the
   version is higher than the last tag, and `src/whatsnew.c` has an entry for it.
2. **Updates `VERSION` and `CHANGELOG.md`.** If any later step fails before the
   commit, both are restored.
3. **Builds and tests:** host build and `ctest`, then `scripts/package.sh`, which
   does the device build and writes `dist/`: `dist/app/` (the app and its files)
   and `dist/debug/` (the debug app), each zipped on its own.
4. **Writes `dist/update.json`** with `scripts/make-manifest.py`.
5. **Commits** "Release vX.Y.Z" and adds an annotated tag.
6. **Pushes** `main` and the tag over SSH. **If a push fails it stops**: nothing is
   published, and the commit and tag stay local.
7. **Publishes** with `gh release create`. The release holds:
   - the two zips (`al-saheefa-pocketbook.zip` and `al-saheefa-debug.zip`);
   - `update.json`;
   - every installed file as its own asset.

If publishing fails after the push (for example GitHub refuses a file), fix the
problem and run `scripts/release.sh --publish X.Y.Z notes.txt`. This only creates
the release for the tag that is already pushed. It refuses if anything the app is
built from changed since the tag.

The Claude Code skill `.claude/skills/release` describes the same steps for an agent.

## Release assets

| Asset | Installed as |
|---|---|
| `al-saheefa-pocketbook.zip` | manual install of the app: unzip into `applications` (`rssreader-pocketbook.zip` before 2.0.0) |
| `al-saheefa-debug.zip` | the debug app alone, only for reporting a problem (`rssreader-debug.zip` before 2.0.0) |
| `update.json` | the manifest read by the app |
| `rssreader-app.bin`, `rssreader-debug-app.bin` | `applications/rssreader.app`, `applications/rssreader-debug.app` |
| `cacert.pem`, `sources-sample.json` | `applications/rssreader/<name>` |
| `IBMPlexSansArabic-Regular.ttf`, `IBMPlexSansArabic-Bold.ttf` | `applications/rssreader/fonts/<name>` |
| `Literata36pt-Bold.ttf`, `Rakkas-Regular.ttf` | `applications/rssreader/fonts/brand/<name>` (the fonts of the app's name) |
| `LICENSE`, `NOTICES`, `OFL-IBM-Plex-Sans-Arabic`, `OFL-Literata`, `OFL-Rakkas` | `applications/rssreader/licenses/<name>` (no extension, so the Library doesn't list them) |

`update.json`:

```json
{"version": "1.2.0", "notes": "- …",
 "files": [{"asset": "rssreader-app.bin", "path": "rssreader.app", "size": 1346966,
            "sha256": "…"}, …],
 "remove": ["rssreader/log.txt", "rssreader/LICENSE.txt", "rssreader/fonts/OFL.txt", "rssreader/NOTICES"]}
```

The debug app's entry has `"optional": true`: the app updates it only where it is
already installed, so nobody gets it without asking for it. Updaters before 1.4.0
ignore the field and install it once; that's harmless.

`remove` comes from `packaging/removed-files.txt`: files older versions installed
that the app no longer ships. When a file stops being shipped, add its path there.
A trailing `/` removes a folder only when it is empty. The manifest script refuses
an entry that is also a shipped file.

Asset names must be unique, because GitHub release assets have no folders. The
manifest script stops if two files in `dist/` would get the same name. GitHub
refuses uploads ending in `.app`, so `x.app` is uploaded as `x-app.bin`. The
manifest's `path` says where each file goes, so the name doesn't matter to the app.
The script copies the files under their asset names into `build-release/assets/`.

## How the app updates

**Settings → Check for updates:**

1. It connects to Wi-Fi.
2. It downloads
   `https://github.com/ibnsamy96/pocketbook-rss-reader/releases/latest/download/update.json`.
   GitHub redirects this to the newest release, so no API calls or tokens are needed.
3. It compares the version with its own (`version_cmp`).
4. If the release is newer, it shows the notes, with **Later** and **Update**.

**Update** (`update_install` in `src/update.c`):

1. It skips files whose SHA-256 already matches the installed file.
2. It downloads every other file from `…/releases/download/vX.Y.Z/<asset>` to
   `<path>.new`, and checks the size and SHA-256.
3. **Only when all files are good**, it puts each `.new` file in place: the installed
   file is first renamed to `<path>.old`, then `.new` is renamed over it.
   `rssreader.app` goes last, and `.app` files get mode 0755.
4. When every file is in place it deletes the `.old` copies and the `remove` paths (a
   missing one is fine), then runs `sync()`.
5. On any failure, or a **cancel**, the `.old` files are renamed back, files that had no
   old copy are deleted, and the `.new` files are deleted: the installed app is
   unchanged and `update_install` returns `UPD_CANCELLED` (or the error).
   The cancel flag (`Cancel` or Back on the progress box) stops a download at once
   (`net_set_abort_flag`) and is checked before each file is put in place. After the
   last file it is too late, and the box no longer shows Cancel.
   The install runs in a worker thread; the screen polls its progress every 300 ms.
   After a power cut in the middle, the next start cleans up
   (`update_clean_leftovers`): `.new` files are deleted, and an `.old` file is put back
   if its file is missing, otherwise deleted.
6. The screen shows a progress bar for each phase: downloading (megabytes, redrawn
   every 2%, from `net_set_progress`) and installing (one step per file, then the
   deleting the old files and the sync), with a note and a **Cancel** button.
7. The app says it will close, and closes after 8 seconds or on OK; the user opens it
   again. The running process keeps
   the old binary until it exits, which is normal on Linux.

**Safety:**
- Paths from the manifest are checked by `update_path_ok`. They must be relative,
  with no `..`, and may only be `rssreader.app`, `rssreader-debug.app` or files
  inside `rssreader/`.
- User data (`settings.json`, `sources.json`, articles, images, `run.log`) is never
  in the manifest, so an update never touches it. `update_remove_path_ok` also
  refuses to delete `settings.json`, `sources.json`, `deleted.json`, `articles/` and
  `images/`.
- **Every start** the app deletes the same list itself (`update_remove_obsolete`,
  built from `removed-files.txt` by CMake). An update is installed by the *old* app,
  whose updater may not know `remove`, and a zip copied over an old install has no
  manifest at all.

**The repository must be public.** Release files of a private repository need a
login, so the app would get a 404 and report "Could not reach the update server".

## Testing updates on the PC

`update_cli <releases-base-url> <applications-dir> [current-version]` runs the same
code against any server. A local test:

```sh
cp -r dist /tmp/rel && rm /tmp/rel/*.zip && echo x >> /tmp/rel/rssreader.app
python3 scripts/make-manifest.py /tmp/rel 9.9.9 "" /tmp/staged > /tmp/assets
mkdir -p /tmp/srv/latest/download /tmp/srv/download/v9.9.9
cp /tmp/rel/update.json /tmp/srv/latest/download/
xargs -a /tmp/assets cp -t /tmp/srv/download/v9.9.9/
(cd /tmp/srv && python3 -m http.server 8799) &
cp -r dist /tmp/apps
build-host/update_cli http://127.0.0.1:8799 /tmp/apps 1.0.0   # install: ok
```

Change a byte in a served file to check that a bad checksum leaves `/tmp/apps`
untouched. `build-arm/update_cli_arm` runs the same test under `qemu-arm`.
