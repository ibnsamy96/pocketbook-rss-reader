---
name: update-website
description: Keep the app's one-page website (the sibling repo ../pocketbook-rss-reader-site, Astro + TypeScript, English and Arabic) in step with the app. Use whenever a feature is added, changed or removed, when screens or app strings change, and after every release (the release skill points here).
---

# Update the app's website

The website lives in its own repo next to this one:
`/home/wasil/personal/pocketbook-rss-reader-site` (GitHub `ibnsamy96/pocketbook-rss-reader-site`,
private; the owner deploys it to Cloudflare by pushing to `main`). It describes the app's
features with real app screenshots, so it must change when the app does.

## When

- **A feature is added, changed or removed** → update the texts (and the screenshot)
  in the same session as the app change, after the app work is committed.
- **A screen looks different** (new README screenshots) → refresh the site's screenshots.
- **After every release** → set the new version.

## Steps

1. **Version**: `src/data/app.ts` → `version` (after a release).
2. **Texts**: every text is in `src/i18n/en.ts` and `src/i18n/ar.ts`, with the same keys
   (`ar.ts` is typed against `en.ts`; a missing key fails `npm run check`). Write both
   languages, in the app's own words (the names of its buttons in each language, from
   `src/i18n.c`). Only state what the app really does; take facts from the README.
   - A main feature: `tour.items` (name and description) plus its screens in
     `src/data/features.ts` (an English and an Arabic screenshot name). Keep about 10.
   - A smaller feature: one line in `more.items`.
   - Native facts, install steps, the agent section and the FAQ: `native`, `install`,
     `yours`, `faq`. Update them if the change makes any of them untrue (for example
     supported devices, limits, how updates work, file or doc names in this repo).
3. **Screenshots**: names in `src/data/screens.ts` are files in this repo's
   `screenshots/`. Add any new one there, then run `npm run screens` in the site repo
   (it copies and converts them to WebP in `public/screens/`).
4. **Check**:
   ```sh
   cd /home/wasil/personal/pocketbook-rss-reader-site
   npm run check && npm run build
   npx astro preview --port 4321 &   # stop it afterwards (only that process)
   podman run --rm --network=host --ipc=host -v "$PWD":/site:Z -w /site \
     mcr.microsoft.com/playwright:v1.66.1-noble node scripts/check-ui.ts
   podman run --rm --network=host --ipc=host -v "$PWD":/site:Z -w /site \
     mcr.microsoft.com/playwright:v1.66.1-noble node scripts/shots.ts
   ```
   (Chromium can't run directly on this machine; the container has its libraries. Use
   the image version that matches `playwright` in the site's package.json.)
   `check-ui.ts` must print no FAIL. Look at the changed sections in `shots/`
   (English and Arabic, desktop and 390 px), especially the feature tour.
5. **Commit and push** in the site repo, over SSH, small commits, no attribution lines.
   Pushing to `main` deploys it, so tell the user what changed on the page.

## Rules for the page

- Links to other websites use `src/components/ExtLink.astro` (new tab, `rel="noopener"`,
  a hidden "opens in a new tab" for screen readers). `check-ui.ts` fails otherwise.
- The feature tour: titles in the list on one side, the chosen title's description
  beside the device, never inside the list.
- Black, white and the app's three grays only; follow `docs/design.md` in the site repo.
- Never change the site repo's visibility or settings, and never deploy it yourself.
