# Architecture

Plain C99 on the PocketBook SDK (InkView). One source tree builds both the device app
and PC tools that render the same screens to PNG.

## Code layout

| File | Purpose |
| --- | --- |
| `src/text.c` | text engine: FriBidi (bidi levels) + own L2 reordering + HarfBuzz shaping + FreeType rendering, line breaking, ellipsis, font fallback |
| `src/fonts.c` | font registry: scans font folders, groups TTF/OTF files into families |
| `src/search.c` | text folding (case, Arabic letter variants, tashkeel) and article search |
| `src/gfx.c` | 8-bit canvas, shown via InkView `DrawBitmap` + partial/full updates (saved as PNG on the PC); anti-aliased lines, circles, triangles |
| `src/icons.c` | icons drawn with gfx shapes (status icons, search, share) |
| `src/feed.c` | RSS 2.0 / RDF / Atom parser (expat), dates, images (media:*, enclosure) |
| `src/html.c` | HTML to text, main-article extraction, og:image discovery |
| `src/charset.c` | windows-1256, ISO-8859-6, windows-1252 to UTF-8 |
| `src/net.c` | libcurl downloads (one reused handle, retry on timeout), failure reasons, abort flag, Wi-Fi connect |
| `src/img.c` | picture decoding (stb_image), list thumbnails and article pictures |
| `src/store.c` | settings, sources, article index, 50-per-source limit, export/merge |
| `src/sync.c` | refresh: sources-file sync (http or file), feeds, full text, pictures; status table shared with the overlay |
| `src/i18n.c` | English and Arabic string tables |
| `src/ui.c` | screen stack, hit testing, dialogs, progress, header with icon button, shared article row, RTL mirroring helpers |
| `src/ui_list.c`, `ui_article.c` | news list, paginated article |
| `src/ui_search.c` | search results |
| `src/ui_share.c` | share panel: QR code (`third_party/qrcodegen`) and link |
| `src/ui_refresh.c` | refresh overlay: worker thread, timer, per-line partial updates, cancel |
| `src/ui_fonts.c` | font list with previews, "How to add a font" page |
| `src/ui_sources.c` | manage sources: checkboxes, bulk delete, export |
| `src/ui_form.c` | source details (add/edit/delete), Import screen |
| `src/ui_files.c` | `.json` file picker |
| `src/ui_settings.c` | language, font, sources file |
| `src/main_device.c` | InkView event loop, touch/keys, keyboard, platform hooks |
| `src/platform.h` | services the UI needs from the device (or the PC test driver) |

## Data files

Stored in `applications/rssreader/` (the folder next to the binary, found through
`/proc/self/exe`):

| Path | Contents |
| --- | --- |
| `settings.json` | language, font (`{"family","regular","bold"}` file paths, absent = default), sources-file URL, deleted imported sources ("ignored") |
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

## Fonts

- Folders, in priority order: the app's `rssreader/fonts` (bundled), `/mnt/ext1/system/fonts`
  (InkView's `USERFONTDIR`, where users add fonts), `/mnt/ext2/system/fonts` (SD card),
  `/ebrmain/fonts` (`SYSTEMFONTDIR`, firmware fonts). A family found twice keeps the first.
- `fonts_scan` opens each file with `FT_New_Face` (header only), skips files without a
  Unicode charmap or without Latin/Arabic letters, and picks per family the face closest
  to weight 400 (regular) and to 700 (bold, from OS/2 `usWeightClass`).
- `text.c` has three font roles: **main** (the chosen font), **fallback** (bundled IBM
  Plex, always loaded) and **preview** (font list rows only). Glyph and HarfBuzz caches are
  keyed by face id.
- **Fallback**: each paragraph is split into script runs (HarfBuzz script property;
  common and inherited characters join the run around them). A run uses the main font
  only if it has a glyph for every non-ignorable character, otherwise the fallback. The
  per-character choice is made once per paragraph, so measuring and drawing agree, and
  runs are split by bidi level and font before shaping.
- Line height and ascent are the larger of the main and fallback fonts.
- No bold file: HarfBuzz synthetic bold (`hb_font_set_synthetic_bold`) widens advances
  and FreeType `FT_Outline_EmboldenXY` thickens outlines by the same amount.

## Search

`search_normalize` folds Latin and Latin-1 capitals; أ إ آ ٱ → ا, ة → ه, ى → ي; drops
tashkeel (U+064B–U+065F, U+0670), tatweel and invisible bidi marks; collapses white
space. `search_articles` checks titles and summaries in memory and reads an article's
text file only when those don't match. It is a substring match.

## Refresh overlay

- `sync_status_t` holds one line per source (plus the sources file), guarded by a
  mutex, with a version counter. `sync_run` (worker thread, `platform_run_async`)
  updates it; after the sources file is read the source lines are rebuilt.
- Per source: feed (state *loading*), then the count of new items (`0 of N`), then one
  step per article including its page and picture. Page or picture download failures
  make it *partly done*; feed failures become a reason via `net_error_t`
  (resolve/connect → no internet, timeout, 404/410 → not found, 5xx → server error) or
  *invalid feed* when parsing finds no items.
- The UI thread polls with a 300 ms InkView timer (`platform_timer`), redraws only the
  changed lines with a partial update each, and changes page to keep the busy line
  visible. While the overlay is up, the screen below is not drawn, because the worker
  is changing the store.
- Cancel sets an atomic flag. curl's progress callback aborts the current transfer, and
  the remaining lines become *skipped*. The index is saved after each source, so
  downloaded articles stay. On app exit, `ui_shutdown` cancels and waits up to 5 s.
- No connection at all is detected before the overlay opens (`platform_connect`), so it
  shows one message.

## Share

QR codes come from Nayuki's qrcodegen (MIT, v1.8.0, `third_party/qrcodegen`): byte mode,
ECC M (boosted when it fits), whole pixels per module (about 62% of the screen width),
4-module quiet zone. The link is percent-encoded (`net_escape_url`) first. InkView has
no clipboard API, so there is no Copy button.

## TLS notes

- The SDK's libcurl uses **NSS**. NSS can't read PEM bundles without libnsspem, so
  `net.c` uses NSS's built-in roots and sets no CAINFO.
- Current firmware (seen on a PB632: ICU 73, OpenSSL 3) ships a libcurl built with
  **OpenSSL**. The app then uses `rssreader/cacert.pem` as CAINFO, in case the system
  CA store is missing.
- The backend is detected at runtime from `curl_version_info()->ssl_version`.
- Certificate verification is always on.
