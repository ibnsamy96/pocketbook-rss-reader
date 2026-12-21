# PocketBook RSS Reader

A simple, native RSS/Atom news reader for the PocketBook 632 (Touch HD 3), built with
the official PocketBook SDK (InkView, C). It has full Arabic support (letter joining,
right-to-left text, mixed Arabic/English/numbers), an Arabic or English interface, and
offline reading.

## Screenshots

| News list | القائمة | Article | المقال |
| --- | --- | --- | --- |
| <img src="screenshots/list-en.png" width="200"> | <img src="screenshots/list-ar.png" width="200"> | <img src="screenshots/article-en.png" width="200"> | <img src="screenshots/article-ar.png" width="200"> |

| Article, page 2 | Settings | الإعدادات | المصادر |
| --- | --- | --- | --- |
| <img src="screenshots/article-ar-page2.png" width="200"> | <img src="screenshots/settings-en.png" width="200"> | <img src="screenshots/settings-ar.png" width="200"> | <img src="screenshots/sources-ar.png" width="200"> |

| إضافة مصدر | Import | Refreshing | First run |
| --- | --- | --- | --- |
| <img src="screenshots/add-source-ar.png" width="200"> | <img src="screenshots/import-en.png" width="200"> | <img src="screenshots/refresh-en.png" width="200"> | <img src="screenshots/empty-ar.png" width="200"> |

Rendered by `ui_shots` (see Building) at the reader's resolution, 1072×1448.

## Install

1. Connect the reader to a computer by USB. It shows up as a drive.
2. Copy the contents of the release zip (`dist/rssreader-pocketbook.zip`) into the
   **`applications`** folder on the drive, so that you have:
   ```
   applications/rssreader.app
   applications/rssreader/fonts/IBMPlexSansArabic-Regular.ttf
   applications/rssreader/fonts/IBMPlexSansArabic-Bold.ttf
   applications/rssreader/fonts/OFL.txt
   ```
3. Eject the drive. **RSS Reader** appears in the Applications menu.

`rssreader-debug.app` is optional. It is only needed if the app does not start (see
Troubleshooting).

To uninstall, delete `applications/rssreader.app` and the `applications/rssreader` folder.

## Use

On first start the app comes with two feeds, **الجزيرة نت** (Arabic) and **BBC News**
(English). Press **Refresh** to download them. You can delete them in Settings →
Sources, and they will not come back.

**News list** (newest first). Each article shows its picture (if any), title, source,
date and the first two lines of text.

- Tap an article to read it.
- Turn pages with the page keys, the arrows under the list, or by swiping.
- **Refresh** connects to Wi-Fi (using the reader's saved networks), re-reads the
  sources file if you imported one, and downloads new articles. A source that fails is
  skipped. The others still update, and a summary at the end shows how many failed.
- **Add source**: type a name and a feed URL (RSS or Atom). If you leave the name empty,
  the site's address is used.
- **Import**: enter the URL of a sources file (see below).
- **Settings**: interface language, the sources file, and the list of sources (where you
  can delete a source).

**Article.** The picture, title, source, date and the full text, split into pages (no
scrolling).

- Next page: tap the right third of the screen (left third in Arabic), press the
  forward page key, or swipe.
- Previous page: the opposite side, the other key, or swipe the other way.
- Back (top corner, or the Back key) returns to the list at the same place.
- Text direction follows the article's language. An Arabic article is laid out right to
  left even when the interface is in English, and the reverse.

Full text comes from the feed when it includes it (`content:encoded` or Atom `content`).
Otherwise the app downloads the article page once, at refresh time, and extracts the
main text, so reading is fully offline afterwards.

## Sources file (JSON)

Put a file like this anywhere it can be downloaded (a GitHub gist "raw" link, your own
server, etc.) and enter its URL in **Import**:

```json
{
  "sources": [
    { "name": "الجزيرة نت", "url": "https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/73d0e1b4-532f-45ef-b135-bfdff8b8cab9" },
    { "name": "BBC News", "url": "https://feeds.bbci.co.uk/news/rss.xml" }
  ]
}
```

- `url` must start with `http://` or `https://`. Entries without a valid URL are
  skipped, and so are duplicates (the same URL twice, or a URL you already added).
- `name` is optional. The site's address is used if it is missing.
- The file is downloaded again on **every refresh**. Edit it online to add or remove
  sources on the reader. Sources that disappear from the file are removed together with
  their articles. Sources you added by hand are never touched.
- If you delete an imported source on the reader, it stays deleted even if it is still
  in the file.
- **Settings → Stop syncing** forgets the file. The sources it brought in become normal
  sources that you can keep or delete.
- If the file cannot be downloaded during a refresh, the current sources are kept.

## Settings

- **Language**: English or العربية. It applies immediately and is remembered. In Arabic
  the whole interface is mirrored: text is right-aligned, button order is reversed,
  pictures are on the right, and page turning is reversed.
- **Sources file**: shows the imported URL. Tap it to change it.
- **Sources**: the list of sources, with a Delete button for each.

## Storage

Everything is kept inside `applications/rssreader/`:

| Path | Contents |
| --- | --- |
| `settings.json` | language, sources-file URL, deleted imported sources |
| `sources.json` | your sources |
| `articles/index.json` | the article list |
| `articles/<id>.txt` | article text |
| `images/<id>.thumb`, `images/<id>.jpg` | list thumbnail and article picture (grayscale) |

At most **50 articles per source** are kept. Older ones are deleted, pictures included,
after every refresh. Deleting a source deletes its articles.

## Building

Requirements (host): Linux, `podman`, `cmake`, a C compiler, `python3`.

1. Get the PocketBook SDK (B288 platform, SDK 6.5):
   ```sh
   git clone --depth 1 --branch 6.5 --filter=blob:none --sparse \
       https://github.com/pocketbook/SDK_6.3.0.git ~/pocketbook-sdk/sdk-6.5
   cd ~/pocketbook-sdk/sdk-6.5 && git sparse-checkout set SDK-B288
   ```
2. Fetch HarfBuzz (the SDK has no text shaper; it is compiled into the app):
   ```sh
   scripts/fetch-deps.sh
   ```
3. Build and package:
   ```sh
   scripts/package.sh
   ```
   This builds inside an Ubuntu 22.04 container, because the SDK's compiler needs
   libraries that newer distributions no longer ship. The output is `dist/` and
   `dist/rssreader-pocketbook.zip`. Use `scripts/build-device.sh` to build only
   (`build-arm/`). Set `PB_SDK=/path/to/SDK-B288` for another SDK location.

### Host build and tests

Needs the -dev packages of freetype, harfbuzz, fribidi, libpng, expat and libcurl.

```sh
cmake -S . -B build-host && cmake --build build-host -j
(cd build-host && ctest)                                   # parser, store, text tests
build-host/refresh_cli /tmp/data --import <sources.json URL>   # real refresh on the PC
mkdir -p /tmp/shots && build-host/ui_shots fonts /tmp/data /tmp/shots  # every screen as PNG, EN + AR
```

`build-arm/ui_shots_arm` and `refresh_cli_arm` are the same tools built for the reader's
ARM CPU. Run them with `qemu-arm -L <SDK>/usr/arm-obreey-linux-gnueabi/sysroot`.

### Code layout

| File | Purpose |
| --- | --- |
| `src/text.c` | FriBidi + HarfBuzz + FreeType text engine (Arabic shaping, bidi, line breaking) |
| `src/gfx.c` | 8-bit canvas, shown on screen via InkView (PNG on the PC) |
| `src/feed.c` | RSS 2.0 / RDF / Atom parser (expat) |
| `src/html.c` | HTML to text, main-article extraction, picture discovery |
| `src/charset.c` | windows-1256, ISO-8859-6, windows-1252 to UTF-8 |
| `src/net.c` | libcurl downloads, Wi-Fi connect |
| `src/img.c` | picture decoding and scaling (stb_image) |
| `src/store.c` | settings, sources, article index, 50-per-source limit |
| `src/sync.c` | refresh: import, feeds, full text, pictures |
| `src/i18n.c` | English and Arabic string tables |
| `src/ui*.c` | screens: list, article, sources, settings, forms |
| `src/main_device.c` | InkView event loop, keys, touch, keyboard |

## Testing on the device

Things to check the first time:

1. The app opens and shows "No articles yet". Settings → Sources lists the two default feeds.
2. **Refresh** (optionally **Import** a sources file or **Add source** first). Wi-Fi connects (or a
   clear "no connection" message appears) and progress is shown.
3. Arabic titles in the list are joined properly and read right to left.
4. Open an article, turn pages with both the keys and taps, then go back. The list is
   at the same page.
5. Switch the language to العربية: everything mirrors, and the page keys turn the other way.
6. Delete a source: its articles disappear.

## Troubleshooting

- **Tapping the icon does nothing**: open **rssreader-debug** from the Applications menu.
  It runs the app and writes a report to `rssreader-debug.txt` at the top of the reader's
  storage, with the firmware version, missing libraries and the app's log. Connect USB
  and read or share that file.
- Each run of the app also writes `applications/rssreader/log.txt`.
- If startup fails (for example, the fonts are missing) the app shows the reason on
  screen. Press any key to close it.

## Known limitations

- Built with SDK 6.5. It should run on firmware 6.5 and newer, but has not been
  tested on a real device yet.
- The text-entry keyboard is the firmware's own. How it shows Arabic as you type
  depends on the firmware, but the saved text displays correctly in the app.
- WebP pictures are not supported (JPEG, PNG, GIF and BMP are). Articles with only WebP
  pictures appear without one.
- The first refresh can take a minute or more, because the full page of each new
  article is downloaded for offline reading. Later refreshes only fetch new articles.
- Text extraction from web pages is heuristic. On some sites the article may contain
  a stray line, and if the page download fails only the feed's summary is shown.
- An imported source you deleted stays deleted, even if it is later re-added to the
  file. To get it back, add it by hand.
- Feeds that need a login or JavaScript are not supported.
- Only portrait orientation.

## License

No license has been chosen for the app code yet. Bundled: IBM Plex Sans Arabic (SIL OFL 1.1, `fonts/OFL.txt`), cJSON (MIT),
stb_image (public domain / MIT), HarfBuzz (MIT, compiled in).
