---
name: release
description: Publish a new version of Al-Saheefa (the PocketBook RSS reader) as a GitHub Release (version bump, changelog, build, update.json, tag, SSH push, gh release). Use after each feature or fix the user approves, or when the user asks to release, publish, or bump the version.
---

# Release a new version

The reader updates itself from the newest GitHub Release (Settings → Check for
updates), so every approved change must end up in a release. Details of the
update format and the updater: `docs/releasing.md`.

## Steps

1. **Make sure the work is committed and pushed.** The tree must be clean and on
   `main`. Run the usual checks first (host build, `ctest`, screenshots if the UI
   changed). Every new UI string must exist in both English and Arabic. Features
   added or changed should already be on the website (`update-website` skill).
2. **Pick the version** from `VERSION` and the last tag (`git describe --tags --abbrev=0`):
   - patch (1.2.**3**): fixes only;
   - minor (1.**3**.0): new features or visible changes;
   - major (**2**.0.0): changes that need the user to redo something (data or settings
     not carried over).
3. **Add the "What's new" entry** at the top of `whatsnew_table` in `src/whatsnew.c`:
   the version and its bullets in English and Arabic ("• " at the start of each line,
   written for the reader's owner). The app shows them once, the first time it opens
   after the update. Build, run `ctest` (it checks the table is newest first), and commit.
   The release script refuses to run without this entry.
4. **Write the release notes** in a temp file in the scratchpad, from the same English
   bullets. They are shown on the reader in the "update available" dialog, so keep them
   to about 6 lines.
5. **Run** `scripts/release.sh X.Y.Z <notes-file>` (it takes a few minutes: device build
   in podman). It:
   - checks the version is higher than the last tag;
   - updates `VERSION` and `CHANGELOG.md`;
   - builds and tests;
   - packages `dist/` (`dist/app/` and `dist/debug/`, one zip each);
   - writes `dist/update.json`;
   - commits "Release vX.Y.Z" and tags it;
   - pushes over SSH;
   - runs `gh release create` with the zip, `update.json` and every installed file as an asset.
6. **Check the release**: `gh release view vX.Y.Z` must list
   `al-saheefa-pocketbook.zip`, `al-saheefa-debug.zip`, `update.json`, `rssreader-app.bin`,
   `rssreader-debug-app.bin`, `cacert.pem`, `sources-sample.json`, both
   `IBMPlexSansArabic-*.ttf` files, the name's fonts `Literata36pt-Bold.ttf` and
   `Rakkas-Regular.ttf`, and the licenses `LICENSE`, `NOTICES`,
   `OFL-IBM-Plex-Sans-Arabic`, `OFL-Literata` and `OFL-Rakkas` (no extension: the
   reader's Library must not list them). `al-saheefa-pocketbook.zip` must not contain
   the debug app. (The app is Al-Saheefa since 2.0.0; its files keep the `rssreader`
   names so older updaters accept them.)
7. **Update the website** with the `update-website` skill: the new version in the site
   repo's `src/data/app.ts`, and any feature or screenshot this release changed (if that
   wasn't already done along with the feature). Check, commit and push the site repo.
8. **Tell the user**: the version, what's in it, the release link, and how to update
   (Settings → Check for updates, or the zip from Releases).
   - Check `gh repo view --json visibility`. If it is still PRIVATE, remind them that
     the in-app update can't download anything until they make the repo public.
     They said they'll do this themselves.

## Rules

- **Push over SSH only** (`git@github.com-personal:…`). Never switch the remote to HTTPS
  and never set up git credential helpers. `gh` is only used for the release itself
  (API upload).
- **If a push fails, stop.** The script keeps the commit and tag local and publishes
  nothing. Tell the user, don't retry with another method.
- **Never change the repository's visibility** or any repo settings.
- **Never edit or delete** a published release or tag. If a release is broken, publish a
  new patch version.
- **The installed-files list is generated from `dist/`.** A new file the app needs on the
  reader must be added to `scripts/package.sh` (under `dist/app/`) and stay inside `rssreader/` (the
  updater refuses anything else, see `update_path_ok` in `src/update.c`).
- **If the script fails before the commit**, it restores `VERSION` and `CHANGELOG.md`;
  fix the problem and run it again.
- **If only publishing failed** (the push worked, `gh release create` did not), fix the
  cause and run `scripts/release.sh --publish X.Y.Z <notes-file>`. Don't make a new
  version for that.
- **GitHub refuses some file extensions** (`.app`). The manifest script uploads `x.app`
  as `x-app.bin`, and the manifest's `path` puts it back in the right place.
