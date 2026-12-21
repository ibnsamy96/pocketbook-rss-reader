# PocketBook RSS Reader

A simple news reader (RSS and Atom) for the PocketBook 632 (Touch HD 3). It has full
Arabic support, an Arabic or English interface, and offline reading.

## Screenshots

| News list | القائمة | Article | المقال |
| --- | --- | --- | --- |
| <img src="screenshots/list-en.png" width="200"> | <img src="screenshots/list-ar.png" width="200"> | <img src="screenshots/article-en.png" width="200"> | <img src="screenshots/article-ar.png" width="200"> |

| Article, page 2 | Manage sources | إدارة المصادر | Delete selected |
| --- | --- | --- | --- |
| <img src="screenshots/article-ar-page2.png" width="200"> | <img src="screenshots/manage-en.png" width="200"> | <img src="screenshots/manage-ar.png" width="200"> | <img src="screenshots/delete-ar.png" width="200"> |

| Source details | Add source | Import | استيراد |
| --- | --- | --- | --- |
| <img src="screenshots/source-details-ar.png" width="200"> | <img src="screenshots/add-source-en.png" width="200"> | <img src="screenshots/import-en.png" width="200"> | <img src="screenshots/import-ar.png" width="200"> |

| Added from a file | Settings | الإعدادات | Refreshing |
| --- | --- | --- | --- |
| <img src="screenshots/file-imported-en.png" width="200"> | <img src="screenshots/settings-en.png" width="200"> | <img src="screenshots/settings-ar.png" width="200"> | <img src="screenshots/refresh-en.png" width="200"> |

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
- **Refresh**: connects to Wi-Fi, updates your sources file if you have one, and
  downloads new articles. If a source fails, the others still update, and a summary
  at the end tells you how many failed.
- **Manage**: your sources (see below).
- **Import**: add sources from a file (see below).
- **Settings**: language, sources file.

### Reading an article

You see the picture, the title, the source, the date and the full text, split into
pages (no scrolling).

- **Next page**: tap the right third of the screen (the left third in Arabic), press
  the forward page key, or swipe.
- **Previous page**: the other side, the other key, or swipe the other way.
- **Back** (top corner or the Back key) returns to the list at the same place.
- The text direction follows the article's own language, whatever the interface
  language is.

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
- **Sources file**: the link you sync with. Tap it to change it.
- **Manage sources**: opens the sources screen.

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
HarfBuzz (MIT, compiled in).
