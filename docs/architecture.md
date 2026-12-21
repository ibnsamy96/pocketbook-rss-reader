# Architecture

Plain C99 on the PocketBook SDK (InkView). One source tree builds both the device app
and PC tools that render the same screens to PNG.

## Code layout

| File | Purpose |
| --- | --- |
| `src/text.c` | text engine: FriBidi (bidi levels) + own L2 reordering + HarfBuzz shaping + FreeType rendering, line breaking, ellipsis |
| `src/gfx.c` | 8-bit canvas, shown via InkView `DrawBitmap` + partial/full updates (saved as PNG on the PC) |
| `src/feed.c` | RSS 2.0 / RDF / Atom parser (expat), dates, images (media:*, enclosure) |
| `src/html.c` | HTML to text, main-article extraction, og:image discovery |
| `src/charset.c` | windows-1256, ISO-8859-6, windows-1252 to UTF-8 |
| `src/net.c` | libcurl downloads (one reused handle, retry on timeout), Wi-Fi connect |
| `src/img.c` | picture decoding (stb_image), list thumbnails and article pictures |
| `src/store.c` | settings, sources, article index, 50-per-source limit, export/merge |
| `src/sync.c` | refresh: sources-file sync (http or file), feeds, full text, pictures |
| `src/i18n.c` | English and Arabic string tables |
| `src/ui.c` | screen stack, hit testing, dialogs, progress, RTL mirroring helpers |
| `src/ui_list.c`, `ui_article.c` | news list, paginated article |
| `src/ui_sources.c` | manage sources: checkboxes, bulk delete, export |
| `src/ui_form.c` | source details (add/edit/delete), Import screen |
| `src/ui_files.c` | `.json` file picker |
| `src/ui_settings.c` | language, sources file |
| `src/main_device.c` | InkView event loop, touch/keys, keyboard, platform hooks |
| `src/platform.h` | services the UI needs from the device (or the PC test driver) |

## Data files

Stored in `applications/rssreader/` (the folder next to the binary, found through
`/proc/self/exe`):

| Path | Contents |
| --- | --- |
| `settings.json` | language, sources-file URL, deleted imported sources ("ignored") |
| `sources.json` | `{"sources":[{"name","url","imported"}]}` |
| `articles/index.json` | article metadata, newest first |
| `articles/<id>.txt` | article text, paragraphs separated by `\n` |
| `images/<id>.thumb` | 168×168 grayscale list thumbnail (raw, "PBT1" header) |
| `images/<id>.jpg` | grayscale article picture, at most 960×640 |
| `log.txt` | stderr of the last run |

- Article ids are the first 16 hex characters of FNV-1a 64 over
  `source_url|guid` (or the link, or the title).
- After every refresh, `store_prune` keeps the newest 50 articles per source and deletes
  orphaned files.
- If `sources.json` doesn't exist, the defaults (Al Jazeera, BBC News) are written. If
  the user deletes them, they are not re-added.

## Sources

- **Manual** sources are added by the user (Add, or Import → Choose file, which merges once).
- **Imported** sources come from the synced sources file (`import_url`: `https://…`,
  `file:///…` or a plain absolute path). Each sync replaces the imported set.
  - Imported sources the user deleted are remembered as ignored.
  - Editing an imported source makes it manual. If its URL changed, the old URL is ignored.
- Export writes all sources (no `imported` flag) to
  `/mnt/ext1/rssreader-sources-<date>.json`.

## UI

- Every screen is a `screen_t {enter, draw, action, page}`. Hit regions are rebuilt on
  every draw and matched last-added first.
- All layout uses logical x, mirrored with `mx()` in Arabic. Swipes and page keys are
  mirrored too.
- Article text and per-article metadata follow the article's own direction. The date
  inside metadata is wrapped in a directional embedding, so it never splits.
- A full e-ink refresh is forced after 6 partial updates.

## TLS notes

- The SDK's libcurl uses **NSS**. NSS can't read PEM bundles without libnsspem, so
  `net.c` uses NSS's built-in roots and sets no CAINFO.
- Current firmware (seen on a PB632: ICU 73, OpenSSL 3) ships a libcurl built with
  **OpenSSL**. The app then uses `rssreader/cacert.pem` as CAINFO, in case the system
  CA store is missing.
- The backend is detected at runtime from `curl_version_info()->ssl_version`.
- Certificate verification is always on.
