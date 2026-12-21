# PocketBook RSS Reader

A simple news reader (RSS and Atom) for the PocketBook 632 (Touch HD 3). It has full
Arabic support, an Arabic or English interface, offline reading and search, your choice
of font, and a QR code to open any article on your phone.

## Screenshots

| News list | القائمة | Article | المقال |
| --- | --- | --- | --- |
| <img src="screenshots/list-en.png" width="200"> | <img src="screenshots/list-ar.png" width="200"> | <img src="screenshots/article-en.png" width="200"> | <img src="screenshots/article-ar.png" width="200"> |

| Article, page 2 | Share (QR code) | مشاركة | Search |
| --- | --- | --- | --- |
| <img src="screenshots/article-ar-page2.png" width="200"> | <img src="screenshots/share-en.png" width="200"> | <img src="screenshots/share-ar.png" width="200"> | <img src="screenshots/search-en.png" width="200"> |

| بحث | لا توجد نتائج | Refreshing | جارٍ التحديث |
| --- | --- | --- | --- |
| <img src="screenshots/search-ar.png" width="200"> | <img src="screenshots/search-none-ar.png" width="200"> | <img src="screenshots/refresh-en.png" width="200"> | <img src="screenshots/refresh-ar.png" width="200"> |

| Refresh finished | Fonts | الخطوط | English-only font, Arabic falls back |
| --- | --- | --- | --- |
| <img src="screenshots/refresh-finished-en.png" width="200"> | <img src="screenshots/fonts-en.png" width="200"> | <img src="screenshots/fonts-ar.png" width="200"> | <img src="screenshots/font-fallback-en.png" width="200"> |

| How to add a font | كيف أضيف خطاً | Settings | الإعدادات |
| --- | --- | --- | --- |
| <img src="screenshots/font-help-en.png" width="200"> | <img src="screenshots/font-help-ar.png" width="200"> | <img src="screenshots/settings-en.png" width="200"> | <img src="screenshots/settings-ar.png" width="200"> |

| Manage sources | إدارة المصادر | Delete selected | Source details |
| --- | --- | --- | --- |
| <img src="screenshots/manage-en.png" width="200"> | <img src="screenshots/manage-ar.png" width="200"> | <img src="screenshots/delete-ar.png" width="200"> | <img src="screenshots/source-details-ar.png" width="200"> |

| Add source | Import | استيراد | Added from a file |
| --- | --- | --- | --- |
| <img src="screenshots/add-source-en.png" width="200"> | <img src="screenshots/import-en.png" width="200"> | <img src="screenshots/import-ar.png" width="200"> | <img src="screenshots/file-imported-en.png" width="200"> |

## Install

1. Connect the reader to a computer by USB. It shows up as a drive.
2. Unzip `rssreader-pocketbook.zip` on the computer. Copy everything inside it into the
   **`applications`** folder on the reader. Don't copy the zip file itself, because the
   reader cannot open it.
   ```
   applications/rssreader.app            the app
   applications/rssreader/               fonts, sample sources file, your data
   applications/rssreader-debug.app      optional, see Troubleshooting
   ```
3. Eject the reader. **RSS Reader** appears in the Applications menu.

To update, copy the new files over the old ones. Your sources and articles are kept.
To uninstall, delete `rssreader.app`, `rssreader-debug.app` and the `rssreader` folder.

## Use

The app starts with two feeds: **الجزيرة نت** (Arabic) and **BBC News** (English).
Tap **Refresh** to download them.

### News list

Newest articles first. Each one shows its picture, title, source, date and the first
two lines of text.

- **Tap** an article to read it.
- **Turn pages** with the page keys, the arrows under the list, or a swipe.
- **Search** (the magnifier at the top): see below.
- **Refresh**: see below.
- **Manage**: your sources (see below).
- **Import**: add sources from a file (see below).
- **Settings**: language, font, sources file.

### Refresh

Refresh connects to Wi-Fi first. If there is no connection at all, you get one message
and nothing else happens. Otherwise a screen lists your sources file (if you have one)
and every source, each with its state:

| Icon | Text | Meaning |
| --- | --- | --- |
| empty circle | Waiting | not started yet |
| hourglass | Loading feed… | downloading the feed |
| hourglass | 3 of 10 | downloading the new articles (with their pictures) |
| check mark | 10 of 10 | done |
| check mark | No new articles | done, nothing new |
| warning triangle | 8 of 10 | done, but some articles or pictures could not be downloaded |
| X | a short reason | failed: no internet connection, timed out, feed not found, not a valid RSS or Atom feed, server error, or unknown error |
| dash | Skipped | not done, because you tapped Cancel |

- Only the line that changes is redrawn, so the screen doesn't flash.
- If the list is longer than the screen, it shows the page with the source being
  loaded. Use the page keys or arrows to see the others.
- **Cancel** stops at once. Articles already downloaded are kept.
- A failing source never stops the others.
- At the end you see the number of new articles and how many sources were done, partly
  done and failed. The list stays on screen until you tap **Close**.

### Search

Tap the magnifier at the top of the list, type some words, and confirm. The app
searches the titles, descriptions and full text of all downloaded articles. It works
offline.

- English ignores upper and lower case.
- Arabic matches common spelling variants: أ إ آ and ا are the same, ة and ه are the
  same, ى and ي are the same, and diacritics (tashkeel) and the stretching line (ـ) are
  ignored. For example, searching ايران finds إيران.
- Results look like the main list. Tap one to read it, and Back returns to the results.
  Tap the search box to search again.

### Reading an article

You see the picture, the title, the source, the date and the full text, split into
pages (no scrolling).

- **Next page**: tap the right third of the screen (the left third in Arabic), press
  the forward page key, or swipe.
- **Previous page**: the other side, the other key, or swipe the other way.
- **Back** (top corner or the Back key) returns to the list at the same place.
- The text direction follows the article's own language, whatever the interface
  language is.
- **Share** (top corner) shows a large QR code of the article's link, with the link
  written below it. Scan it with your phone's camera to open the article there.
  There is no Copy button: the reader has no clipboard that other apps could paste from
  (see Known limitations).

Articles are saved on the reader, so you can read them later without Wi-Fi.

### Manage sources

- **Tap a source** to see its details: the full link, whether you added it yourself
  or it came from a sources file, how many articles are saved, and the date of the
  latest one. There you can change its name or link, or delete it.
- **Add**: type a name and a feed link (RSS or Atom). If you leave the name empty,
  the site's address is used.
- **Delete several at once**: tick their boxes (or **Select all**), then tap **Delete**.
  Their articles are deleted too.
- **Export**: saves all your sources to a file named
  `rssreader-sources-<date>.json` in the reader's main folder, the folder you see
  first over USB. Keep it as a backup, or use it on another reader.

## Sources files

A sources file lists feeds in this format:

```json
{
  "sources": [
    { "name": "الجزيرة نت", "url": "https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/73d0e1b4-532f-45ef-b135-bfdff8b8cab9" },
    { "name": "BBC News", "url": "https://feeds.bbci.co.uk/news/rss.xml" }
  ]
}
```

- `url` must start with `http://` or `https://`. Entries without a valid link are
  skipped, and so are duplicates.
- `name` is optional. The site's address is used if it is missing.
- A ready-made example comes with the app: `applications/rssreader/sources-sample.json`.

**Import** offers two ways to use a sources file:

1. **Add from a file on this reader (one time).** Tap **Choose file** and pick a
   `.json` file. The app looks in the main folder, the `Download` folder,
   `applications/rssreader` and the SD card. The sources are added once, exactly as if
   you had typed them, and duplicates are skipped. Use this to restore an Export
   backup, or to try `sources-sample.json`.
2. **Sync with a sources file (kept up to date).** Enter a link and tap **Import**:
   - an online link (`https://…`), for example the "raw" link of a GitHub gist, or
   - a file on the reader, for example `file:///mnt/ext1/my-sources.json`
     (`/mnt/ext1` is the reader's main folder).

   The file is read again on **every Refresh**. Sources you add to the file appear on
   the reader, and sources you remove from it are removed along with their articles.
   Sources you added yourself are never changed by a sync. If the file can't be read,
   your current sources stay as they are.
   - Deleting a synced source on the reader is permanent, even if it's still in the file.
   - Editing a synced source turns it into one of your own sources.
   - **Settings → Stop syncing** disconnects the file. Its sources stay as your own.

## Settings

- **Language**: English or العربية. The change applies immediately and is remembered.
  In Arabic the whole interface is mirrored: text and buttons, picture side, and the
  page-turn direction.
- **Font**: see Fonts below.
- **Sources file**: the link you sync with. Tap it to change it.
- **Manage sources**: opens the sources screen.

## Fonts

**Settings → Font** lists every font the app can use, each one drawn in itself with a
short Arabic and English sample. Tap one to use it everywhere: the list, the articles
and the menus. The choice is remembered. The list includes:

- the font built into the app, IBM Plex Sans Arabic (the default);
- the fonts that come with the reader;
- fonts you add.

TTF and OTF files are supported. If a font has no bold version, the app makes its text
bolder itself where bold is needed.

**Missing letters:** if the font you choose has no Arabic letters (or lacks any other
character), those words are drawn with the built-in font automatically, in the same
line. A whole word always uses one font, so Arabic letters stay joined, and you never
see empty boxes.

### How to add a font

1. Get a `.ttf` or `.otf` font file, for example from fonts.google.com. For Arabic
   text, choose a font that supports Arabic.
2. Connect the reader to your computer with the USB cable, and choose the computer
   connection (PC link) on the reader.
3. Copy the font file into the folder **`system/fonts`** on the reader's drive (on the
   reader this is **`/mnt/ext1/system/fonts`**). Create the folder if it doesn't exist.
   This is the reader's standard folder for added fonts, so the reader's own book
   app can use the font too. Fonts in `system/fonts` on the SD card are found as well.
4. Disconnect the cable, open the app, go to **Settings → Font**, and choose the font.

The list is updated each time you open it, so there's no need to reinstall anything.
**Rescan fonts** checks the folders again. The same steps are on the
**How to add a font** page in the app.

## Your data

Everything is stored in `applications/rssreader/` on the reader. At most **50
articles per source** are kept. Older ones and their pictures are deleted
automatically.

## Troubleshooting

- **Tapping the icon does nothing**: open **rssreader-debug** from the Applications
  menu. It writes a report to `rssreader-debug.txt` in the reader's main folder.
  Connect USB and send that file to whoever is helping you.
- **A startup problem** (for example missing fonts) is shown on screen. Press any key
  to close it. Check that the `rssreader` folder was copied next to `rssreader.app`.
- **"No internet connection"**: connect to Wi-Fi once from the reader's own settings,
  then try again.
- Each run writes a log to `applications/rssreader/log.txt`.

## Known limitations

- **No Copy button for links.** PocketBook's app toolkit (InkView) has no clipboard,
  and no other app on the reader could paste a link anyway. The share screen shows a
  QR code and the link as text instead.
- Fonts in TrueType Collection files (`.ttc`) are not listed, and a font's italic
  version is not used.
- Search finds the words exactly as typed, after the spelling folding above. It
  doesn't handle other word forms (for example, singular and plural).
- Typing uses the reader's own keyboard. How Arabic looks while you type depends on
  the firmware, but the saved text displays correctly in the app.
- WebP pictures are not supported (JPEG, PNG, GIF and BMP are).
- The first refresh can take a minute or more, because each new article's full page is
  downloaded for offline reading.
- Text taken from web pages may sometimes include a stray line. If the page can't be
  downloaded, only the feed's short summary is shown.
- Feeds that need a login or JavaScript are not supported.
- Portrait orientation only.

## For developers

- [docs/building.md](docs/building.md): building, packaging, PC tools and tests.
- [docs/architecture.md](docs/architecture.md): code layout, data files and design notes.
- [docs/device-testing.md](docs/device-testing.md): on-device checklist and debugging.

## License

No license has been chosen for the app code yet. Bundled: IBM Plex Sans Arabic
(SIL OFL 1.1, `fonts/OFL.txt`), cJSON (MIT), stb_image (public domain / MIT),
HarfBuzz (MIT, compiled in), QR Code generator by Project Nayuki (MIT).
