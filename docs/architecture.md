# Architecture

Plain C99 on the PocketBook SDK (InkView). One source tree builds both the device app
and PC tools that render the same screens to PNG.

## Code layout

| File | Purpose |
| --- | --- |
| `src/text.c` | text engine: FriBidi (bidi levels) + own L2 reordering + HarfBuzz shaping + FreeType rendering, line breaking, ellipsis, font fallback; a sink that receives positioned glyphs instead (PDF) |
| `src/brand.c` | the app's name (Al-Saheefa, الصحيفة) drawn in its own fonts: Literata for the English name, Rakkas for the Arabic name (see The name below) |
| `src/applabel.c` | the name on the reader's Applications screen: adds the app's lines to `system/language/<lang>.txt` (see The name below) |
| `src/pdf.c` | small PDF writer: embedded Type0 fonts, ToUnicode, ActualText, JPEG pictures, Flate (zlib); each page compressed as it ends; links, bookmarks (outlines), moving pages, lines, shapes and clipping |
| `src/export.c` | PDF page templates and colour themes, page layout drawn to a PDF or to the screen (preview of any page); header (from page 2) and footer; the article's highlights as bands under the text, their notes numbered in the margin and listed after the article; notes export (PDF, text, Markdown); books: the contents (with links), bookmarks and page numbers across the book, and the cover previews |
| `src/export_cover.c` | the six book covers (Front page, Frame, Block, Minimal, Pattern, Picture), drawn to a PDF or to the screen with the drawing functions `export.c` shares through `export_internal.h` |
| `src/prefs.c` | display and reading choices: theme and colors, reading mode and values, zen, one-time tips, notes view and export choices (saved in `settings.json`) |
| `src/notes.c` | highlights and notes (`notes.json`), kept when their article is deleted |
| `src/tags.c` | the user's tags (`tags.json`): names, colors, ids never reused; the 10-color palette with each color's gray tone and pattern |
| `src/ui_tags.c` | Tags page, a tag's articles, the tag editor, and the tag picker (one article, several, or a source) |
| `src/stats.c` | reading statistics (`reading.json`): page views, opened/finished, per day, hour and weekday; the summary the Statistics page draws |
| `src/update.c` | in-app update from GitHub Releases: `update.json`, version compare, checked download and replace (see releasing.md) |
| `src/sha256.c` | SHA-256 for update checks |
| `src/whatsnew.c` | each version's "What's new" bullets (EN/AR), shown once after an update |
| `src/version.h` | `APP_VERSION` (from `VERSION`) and the releases URL |
| `src/fonts.c` | font registry: scans the reader's font folders, groups TTF/OTF files into families, finds Arabic support, picks Automatic |
| `src/search.c` | text folding (case, Arabic letter variants, tashkeel) and article search |
| `src/gfx.c` | 8-bit canvas, shown via InkView `DrawBitmap` + partial/full updates (saved as PNG on the PC); anti-aliased lines, circles, triangles |
| `src/icons.c` | icons drawn with gfx shapes (status icons, search, share, tag) |
| `src/feed.c` | RSS 2.0 / RDF / Atom parser (expat), dates, images (media:*, enclosure) |
| `src/xml.c` | what feeds and OPML files share before expat reads them: a BOM and spaces skipped, HTML entities and bare `&` rewritten, single-byte charsets (`charset.c`) |
| `src/srcfile.c` | sources files, read and written: the app's JSON (with each source's tag name, maximum and on/off) and OPML (feeds at any depth, folders from the outlines around them; written with one folder per tag). Pure functions: the store imports and exports through them |
| `src/html.c` | HTML to text, main-article extraction, og:image discovery, picture markers and their URLs |
| `src/charset.c`, `charset_tables.c` | windows-1256, ISO-8859-6, windows-1252 to UTF-8 (the code-page tables are in `charset_tables.c`) |
| `src/util.c` | strings, URLs, hashing, dates; file helpers: `file_write` (temp file and rename, for bodies and pictures) and `file_write_safe` (also fsync and a `.bak` of the previous version, for the JSON data files) |
| `src/datafiles.h` | the one list of the user's data files and folders, used by the updater's cleanup (never removes them) and the file picker (never lists them) |
| `src/net.c` | libcurl downloads (one reused handle, retry on timeout), failure reasons, abort flag, Wi-Fi connect |
| `src/img.c` | picture decoding (stb_image), list thumbnails, article picture and pictures in the text |
| `src/store.c` | settings (with suggested words), sources (with the on/off flag), seen headlines, article index and read marks, deleted-article tombstones, per-source maximum (`store_prune`), hand and automatic tags, `.bak` fallback and the damaged-data guard, sources import and export through `srcfile.c` (`store_import_sources`: folders as tags when asked) |
| `src/sync.c` | Check feeds: step 1 `sync_check` (feeds → headlines), step 2 `sync_download` (full text, pictures of the picked ones); `sync_download_one` (one deleted article again, from a note); status table shared with the overlay |
| `src/i18n.c` | English and Arabic string tables |
| `src/ui.c` | screen stack, Menu key (home), hit testing, dialogs, progress, header with icon buttons, shared article row, RTL mirroring helpers |
| `src/ui_list.c`, `ui_article.c` | news list with select mode; paginated article with pictures, read and star toggles, zen, the saved position, highlights, hold-and-drag selection and its bar |
| `src/ui_qr.c` | a text as a QR code (selection or note), cut to what one code holds; `qr_show_link` for a link |
| `src/ui_note.c` | one highlight: quote, note, times, Open in article, Edit, QR, Delete; for a deleted article Download again and Link as QR |
| `src/ui_notes.c` | Notes: by article or all, search, filter panel, select, delete |
| `src/ui_notes_export.c` | notes export screen: file type, grouping, order, what to include, PDF look |
| `src/ui_stats.c` | Statistics page: Overview, Time, Sources and Habits tabs with bar charts |
| `src/ui_display.c`, `ui_reading.c` | Appearance (theme, custom colors, reading mode) and Reading (font, sizes, spacing, preview) |
| `src/ui_search.c` | search results |
| `src/ui_share.c` | share panel: QR code (`third_party/qrcodegen`), link, Export PDF |
| `src/ui_export.c` | PDF export screen: templates, themes, font, preview; also a book's article pages (Done instead of Export) |
| `src/ui_book.c` | Make a book: the name (typed or suggested), the cover cards, the article pages, Make book with progress |
| `src/ui_refresh.c` | Check feeds overlay (checking or downloading): worker thread, timer, per-line partial updates, cancel; owns the headlines of the last check |
| `src/ui_headlines.c` | headlines page: groups per source, ticks, search, Download selected/all; the shared headline row (also drawn as examples on the suggested-words page) |
| `src/ui_keywords.c` | suggested words: word chips, Add word, the two modes with example headlines |
| `src/ui_report.c` | "Debug report" screen shown by `rssreader.app --report-saved <file>` (run by rssreader-debug.app) |
| `src/ui_filters.c` | filter panel over the home list (read status, sources, Reset/Apply); the list shows a view of the store indices that pass `store_article_matches` |
| `src/ui_guide.c` | guide overlay: callouts pointing at the screens' real tap areas (`hit_rect`) over a faded screen; the first-start tour (opening with a welcome card that shows the name) and the "What's new" card |
| `src/ui_fonts.c` | font list with previews (for the app, or for PDFs), "How to add a font" page |
| `src/ui_sources.c` | manage sources: on/off switches, delete mode, export |
| `src/ui_form.c` | source details (add/edit/delete), Add sources page (Add source, Import a JSON file, Import an OPML file) |
| `src/ui_files.c` | file picker for sources files (`.json`, or `.opml` and `.xml`), each shown with its folder's name (Main folder, Download folder, the app's folder, SD card); picking one imports it once (`store_import_sources`), asking first whether an OPML file's folders become tags |
| `src/ui_settings.c` | the settings hub and its small sections: Language (with the no-Arabic-font notice), Sources and words, Device Library, About & help (a masthead with both names) |
| `src/ui_story.c` | About & help → What is Al-Saheefa?: the story of the name and the newspapers, in pages that never split a newspaper's entry |
| `src/ui_licenses.c` | About & help → Licenses: the list, and one license file reflowed into pages (rules, headings, wrapped lines joined) |
| `src/main_device.c` | InkView event loop, touch/keys, keyboard, platform hooks |
| `src/platform.h` | services the UI needs from the device (or the PC test driver) |

## Data files

Stored in `applications/rssreader/` (the folder next to the binary, found through
`/proc/self/exe`):

| Path | Contents |
| --- | --- |
| `settings.json` | language, `library_visible` (0/1), `last_version`, font (`{"family","regular","bold"}` file paths, absent = Automatic), `pdf` (`{"template","theme","font","header","footer","highlights","cover"}`, font absent = the app's font; header = bits title 1, source 2, date 4, absent = 3; footer = bits page number 1, app name 2, site 4, export date 8, absent = 3; highlights 0 off, 1 shown, 2 shown with the notes; cover = the book cover, 0 Front page, 1 Frame, 2 Block, 3 Minimal, 4 Pattern, 5 Picture), `filter` (`{"read":0 all/1 unread/2 read,"star","sources":[urls],"tags":[tag ids],"untagged":true}`, absent = no filters; an article passes the tag part if it has any of the tags, or no tag with `untagged`), `keywords` (`[words]`, at most 50), `suggest` (`"highlight"` or `"tick"`), `excluded` (`[words]`), `theme` (`{"mode":"device|light|dark|custom","bg","fg","invert_pictures"}`), `reading` (sizes, spacing, margin, align; the mode is worked out from the values), `zen`, `tips` (bits of one-time tips shown), `notes_view` (`"article"`/`"all"`), `notes_export` (`{"format","group","newest","include"}`) |
| `notes.json` | `{"notes":[{"id","article_id","article_title","source_name","link","quote","note","start","end","created","edited"}]}`; `start`/`end` are character offsets in the article text (all text blocks in order). The title and quote are copies, so a note outlives its article. After a Download again, `notes_reanchor` moves each highlight whose quote is no longer at `start`/`end` to where the quote is found |
| `tags.json` | `{"next":7,"tags":[{"id":3,"name":"Sport","color":"green"}]}`, at most 50; names are unique after `search_normalize`; `next` keeps ids from being reused. Colors: red, orange, yellow, green, teal, blue, purple, pink, brown, gray |
| `reading.json` | reading statistics: per day (seconds, pages, opened, finished, words), per article, per hour and weekday. One page view counts at most 5 minutes |
| `sources.json` | `{"sources":[{"name","url","disabled","tag","max"}]}`, `"disabled":true` = turned off (not checked, articles kept), `tag` = the tag id its new articles get (`store_add_article` adds it), `max` = most articles kept (absent = no limit, at most 9999). An exported JSON names the tag instead (`srcfile.c`) |
| `seen.json` | headlines already shown on the headlines page `{"seen":[{"id","src"}]}`; the others are marked New. Ids a feed no longer has are dropped when that feed was read without error |
| `deleted.json` | tombstones of deleted articles `[{"id","source_url","time"}]`, kept 90 days or until the source is removed |
| `articles/index.json` | article metadata (with `"read":true`; `"kept":true` for articles kept when their source was deleted, never pruned; `"words"`, counted when saved or the first time shown; `"starred"`, never pruned; `"pos"`, the character offset of the page left, and `"progress"`, 0–100; `"tags"`, up to 8 tag ids; `"auto_tags"`, those of them that came from the source (`store_add_article`, "Tag them too"), which don't protect the article; adding one by hand drops it from the list. Data from before 1.6.0 has no `auto_tags`: the source's own tag counts as automatic), newest first. Ids of tags that no longer exist are dropped when loading |
| `articles/<id>.rsa` | article text, paragraphs separated by `\n`; a paragraph `\x1E<k>` stands for picture k |
| `images/<id>.thumb` | 168×168 grayscale list thumbnail (raw, "PBT1" header) |
| `images/<id>.rsp` | grayscale article picture (JPEG), at most 960×640 |
| `images/<id>_<k>.rsp` | grayscale picture k of the text (JPEG), at most 960×1200 |
| `run.log` | stderr of the last run (copied into the debug report) |

- Bodies and pictures use the made-up extensions `.rsa` and `.rsp`, so the reader's
  Library doesn't list them. With **Show downloaded articles in the Library** on, they are
  `.txt` and `.jpg` instead. `store_apply_library_visibility` renames the files at start
  and when the setting changes; all paths come from `body_path` and `store_picture_path`.
- After the Library setting changes and after a PDF export, `platform_library_scan` asks
  the reader to rescan its files: `SendEventTo(OTHERTASKS, EVT_STARTSCAN, 0, 0)`, the
  same request the Pergamo OPDS app sends. The result is logged in `run.log` ("library
  scan requested, rc N"); the notes still tell how to rescan by hand if it does nothing.
- Article ids are the first 16 hex characters of FNV-1a 64 over
  `source_url|guid` (or the link, or the title).
- After every download, `store_prune` deletes the articles of deleted sources (unless
  kept) and, for each source with a maximum (`max_articles`, 0 = no limit, the default),
  its oldest articles beyond it. Protected articles (`store_article_protected`: starred,
  with a hand-added tag, or kept) are never deleted and not counted. Then it deletes
  orphaned files. `sync_check` offers at most `min(50, max)` headlines per feed.
- JSON data files are saved with `file_write_safe`: temp file, fsync, the old file
  renamed to `<name>.bak`, the temp file renamed into place, fsync of the folder.
  `load_json` falls back to the `.bak`. When a file exists but neither copy parses, it
  is renamed `<name>.broken`, `store_data_damaged()` turns on, and pruning, orphan
  cleanup and the first-start defaults are skipped for that session; the guide shows a
  message instead of the tour.
- The app saves the reading position and statistics on `EVT_BACKGROUND` too
  (`ui_app_background`), since the reader may be turned off while it is in the background.
- If `sources.json` doesn't exist, the defaults (Al Jazeera, BBC News) are written. If
  the user deletes them, they are not re-added.

## Sources

- Every source is the user's own: typed with Add source, or added once from a file
  (Choose file: `srcfile_read_json`, then `store_import_sources`, which skips links
  already there).
- Export asks OPML or JSON (`ui_do_export`), then writes every source to
  `/mnt/ext1/Al-Saheefa-sources-<date>.opml` or `.json` (`store_export_sources`).
- Up to 2.0.0 sources files could also be synced: `sync_files` and `ignored` in
  `settings.json` (`import_url` before that), `sync` (or `"imported":true`) on the
  sources. They are no longer read: when a file still has them, `store_init` saves both
  files again without them (`s_old_sync`), and those sources stay as the user's own.

## Read marks and deleting articles

- `article_t.read` is saved in the index; the list, the article header and the
  end-of-article box change it.
- `store_delete_articles` deletes the text and every `images/<id>*` file, and records a
  tombstone in `deleted.json` (in the data folder root, because `articles/` is cleaned
  of unknown files). Check feeds skips tombstoned ids, so deleted articles are not offered again.

## Pictures in the text

- `html.c` keeps a marker paragraph `\x1E<n>` where an `<img>` sits in the extracted
  content, and returns the picture URLs: the widest `srcset` entry up to 1280 w, else
  `data-src`, `data-lazy-src`, `data-original`, `src`. Pictures under 100 px (by their
  attributes), `data:` URIs and duplicates are skipped.
- Downloading an article fetches up to 12 pictures (`img_process_inline`). The first becomes the
  article picture if there is none; a picture equal to the article picture is dropped;
  a marker whose picture can't be used is removed. A failed download makes the source
  partly done.
- The article screen splits the text at markers into text and picture blocks and
  paginates rows (text lines and pictures); a picture that doesn't fit moves to the
  next page. Summaries and search ignore markers.

## UI

- Every screen is a `screen_t {enter, draw, action, page}`. Hit regions are rebuilt on
  every draw and matched last-added first.
- All layout uses logical x, mirrored with `mx()` in Arabic. Swipes and page keys are
  mirrored too.
- Article text and per-article metadata follow the article's own direction. The date
  inside metadata is wrapped in a directional embedding, so it never splits.
- A full e-ink refresh is forced after 6 partial updates.
- **Themes**: screens always draw with the usual grays. When the canvas goes to the
  screen, a 256-entry table maps each gray between the chosen background and text
  colors; rectangles drawn by `gfx_blit` (pictures) use a second table that keeps their
  tones (or inverts them, by choice). See `gfx_set_palette`.
- **Selection**: the device sends a hold (`EVT_POINTERLONG`/`HOLD`) only when the finger
  stayed near where it went down; `ui_hold`, `ui_drag` and `ui_release` reach the article
  page. `text_layout_hit` and `text_layout_range_rects` map points to characters and
  back, bidi included. While dragging, only the band of changed lines is redrawn with
  the fast black-and-white update, at most every 60 ms; the release does a normal
  partial update to bring back the grays. Highlight tap areas are added after the page
  tap zones, so they win.
- **Tag colors**: `tag_swatch` draws a tag's gray pattern with `gfx_blit`, so it keeps
  its tones in every theme, and records the rectangle with `gfx_color_rect`. On the
  device, `gfx_update` paints recorded rectangles with `FillArea(x, y, w, h, 0xRRGGBB)`
  after `DrawBitmap` when `GetHardwareDepth()` is more than 8 (color screens); the
  632 reports 8 and keeps the pattern. Anything filled over a recorded rectangle removes
  it, and `gfx_clear` clears them. `gfx_save_png_color` (host) writes the screen as a
  color reader would show it. `run.log` records the screen depth at start.
- **Tag chips** (`tag_chip`) are mirrored like the rest of the interface; under an
  article's meta line and in list rows they flow in the article's direction.

## Fonts

- The app ships IBM Plex Sans Arabic (Regular, Bold) in `rssreader/fonts/`
  (`FONT_BUNDLED`, scanned first), with its license in `rssreader/licenses/` (see
  Licenses below). It was dropped in 1.3.0 for the reader's own fonts
  and brought back in 1.4.1: some readers have fonts whose cmap and GSUB claim Arabic
  but whose glyphs are boxes, which the scan can't detect. Then the reader's folders, in priority order: `/mnt/ext1/system/fonts`
  (InkView's `USERFONTDIR`, where users add fonts), `/mnt/ext2/system/fonts` (SD card),
  `/ebrmain/fonts` (`SYSTEMFONTDIR`, firmware fonts). A family found twice keeps the first.
- `fonts_scan` opens each file with `FT_New_Face` (header only), skips files without a
  Unicode charmap or without Latin/Arabic letters, and picks per family the face closest
  to weight 400 (regular) and to 700 (bold, from OS/2 `usWeightClass`). A family has
  **Arabic** when its regular face has ا ب ل م ي ه and a GSUB table (HarfBuzz needs it to
  join the letters).
- **Automatic** (`pick_auto`, the first entry of the list, `FONT_AUTO`): the fallback is
  the app's own font when it is there; otherwise the best family with Arabic and Latin (names preferred: Noto Sans Arabic (UI), Noto
  Naskh Arabic, DejaVu Sans, …; then a real bold face). With no such family it is the best
  Arabic-only family plus the best Latin family as the main font, or the best Latin family
  alone. `fonts_apply` hands it to `text.c`; `settings.json` without a font means
  Automatic. `run.log` names the pick.
- **No font with Arabic** (`fonts_arabic_ok` false): Settings shows a notice in English,
  tapping العربية shows it as a message, and a saved Arabic setting is shown in English
  until a font is found. No usable font at all: the startup error (firmware font).
- `text.c` has five font roles: **main** (the chosen font, or Automatic's main font),
  **fallback** (Automatic's fallback, always loaded), **preview** (font list rows and
  PDF export), and **brand** and **brand Arabic** (the name's fonts, see The name
  below). A face id is role × 2 + style, so there are 10 (`TEXT_MAX_FACES` is 16, the
  most the PDF sink and `pdf.c` take). Glyph and HarfBuzz caches are keyed by face id.
- **Fallback**: each paragraph is split into script runs (HarfBuzz script property;
  common and inherited characters join the run around them). A run uses the main font
  only if it has a glyph for every non-ignorable character, otherwise the fallback. The
  per-character choice is made once per paragraph, so measuring and drawing agree, and
  runs are split by bidi level and font before shaping.
- Line height and ascent are the larger of the main and fallback fonts.
- No bold file: HarfBuzz synthetic bold (`hb_font_set_synthetic_bold`) widens advances
  and FreeType `FT_Outline_EmboldenXY` thickens outlines by the same amount.

## The name

- The app is **Al-Saheefa** (الصحيفة, "the newspaper"); before 2.0.0 it was RSS Reader.
  Its files keep their old names (`rssreader.app`, `rssreader-debug.app`, the
  `rssreader/` folder): the updaters of earlier versions accept only those paths
  (`update_path_ok`), and the user's data stays where it is.
- `brand.h` has the names (`BRAND_EN`, `BRAND_AR`) and the fonts' file names. The
  fonts are in `rssreader/fonts/brand/`: Literata 36pt Bold (the English name) and
  Rakkas (the Arabic name), with their licenses in `rssreader/licenses/`. `fonts_scan`
  only reads the top of each folder, so they are never in the font list.
- `brand_load` hands both files to `text_set_brand`. `text_brand_begin` swaps the main
  and fallback roles for the brand roles until `text_brand_end`, so a layout made in
  between uses Rakkas for Arabic and Literata for Latin through the usual fallback.
  Without the files (or with only one), the name is drawn in the app font, in bold.
- `brand_draw` draws one name: `BRAND_UI` is the interface language's. The Arabic name
  is drawn 18% larger, so both names look the same size. `brand_draw_middle` centers
  a name on a line; Rakkas's letters sit high, so the Arabic name is moved down by a
  fifth of its size.
- Where it shows: the home header (`HEADER_BRAND`: `draw_header_buttons` draws the
  name instead of a title), About & help (both names between rules, like a newspaper's
  masthead), What is Al-Saheefa? (`ui_story.c`), the welcome card of the first-start
  tour, the PDF producer and font names, the user agent, the startup errors, and the
  file names the app writes (sources export, debug report).
- The story is one string per language (`S_STORY_TEXT`) with a small markup: a blank
  line between paragraphs, `## ` for a heading, `@year|name|text` for a newspaper.
  `ui_story.c` lays it out in blocks, and the pages never end on a heading or a
  newspaper's name, nor split an entry.
- **The Applications screen.** The firmware names a user app after its file
  (`rssreader.app` is "Rssreader"), unless the language file has an `@Rssreader=` line.
  It reads `system/language/<lang>.txt` (InkView's `USERLANGPATH`) on top of its own
  translations (`SYSTEMLANGPATH`, or `/ebrmain/cramfs/language` on firmware 6). At each
  start `applabel_update(currentLang(), …)` makes sure that file has
  `@Rssreader`/`@rssreader` and `@Rssreader-debug`/`@rssreader-debug` (both cases,
  because guides differ) with the name in Arabic for an `ar*` language and in English
  otherwise. `applabel_merge` is a pure function (tested in `test_applabel.c`): it
  keeps every other line and the file's line endings, changes only the app's lines
  before the first `[section]`, and returns NULL when nothing changes, so the file is
  written only then. A file with a NUL byte is left alone (the merge works on text). A missing file is made only when the reader's own file gives the
  language's name for its first line. `run.log` has the result and what
  `GetLangText("@Rssreader")` returns. The new name shows after the reader restarts.

## Licenses

- `rssreader/licenses/` holds `LICENSE` (the app), `NOTICES` (the libraries built into
  it), `OFL-IBM-Plex-Sans-Arabic` (the app font), and `OFL-Literata` and `OFL-Rakkas`
  (the name's fonts, since 2.0.0). They have no extension, because the
  reader's Library lists files by extension and showed the old `fonts/OFL.txt`; before
  1.8.0 `NOTICES` was in the data folder root. Both old paths are in
  `packaging/removed-files.txt`.
- `ui_licenses.c` reads a file when it is opened and reflows it: lines wrapped at about
  75 characters are joined (a line shorter than 55 characters, or one that starts an
  item such as `a)` or `1.`, keeps its break), blank lines separate paragraphs, a line
  of `=`/`-` becomes a rule (never at the bottom of a page), and a short line in
  capitals, or the first line after a rule, becomes a bold heading. The texts are
  English, so they are always left to right; the header and pager follow the interface.
- `scripts/package.sh` refuses to package a file with an extension the Library reads.

## Search

`search_normalize` folds Latin and Latin-1 capitals; أ إ آ ٱ → ا, ة → ه, ى → ي; drops
tashkeel (U+064B–U+065F, U+0670), tatweel and invisible bidi marks; collapses white
space. `search_articles` checks titles and summaries in memory and reads an article's
text file only when those don't match. It is a substring match.

## Check feeds

- **Step 1, `sync_check`**: for each source that is on, downloads and parses the feed
  and keeps, in a `headlines_t` in memory, every item that is not stored and not
  deleted (tombstones): title, link, date, feed content and summary, picture URL. New
  ones (not in `seen.json`) come first in each source. A title containing a suggested
  word (`store_title_suggested`, normalized like search) is *suggested*, and *picked*
  in "tick" mode. The overlay line ends as *N headlines, M new* (`SS_HEADLINES`).
- **The headlines page** (`ui_headlines.c`) shows them grouped by source. Opening it
  records every headline in `seen.json` and prunes, for each feed read without error,
  the ids it no longer has. Back drops the headlines.
- **Step 2, `sync_download`**: a new status table with one line per source with picked
  headlines (`sync_status_new_download`). Each picked item goes through
  `download_item`: page fetch and text extraction when the feed's text is short,
  pictures, `store_add_article`. Prune and save at the end. The feeds are not
  downloaded again.
- `sync_run` does both steps and picks everything (command-line tools).

## The overlay

- `sync_status_t` holds one line per source, guarded by a mutex, with a version
  counter. The worker thread (`platform_run_async`) updates it.
- Per source in step 1: feed (*loading*), then the headline counts; in step 2: `0 of N`,
  then one step per article including its page and pictures. Page or picture download
  failures make it *partly done*; feed failures become a reason via `net_error_t`
  (resolve/connect → can't reach resource, timeout, 404/410 → not found, 5xx → server error) or
  *invalid feed* when parsing finds no items.
- The UI thread polls with a 300 ms InkView timer (`platform_timer`), redraws only the
  changed lines with a partial update each, and changes page to keep the busy line
  visible. While the overlay is up, the screen below is not drawn, because the worker
  is changing the store.
- After step 1, the headlines page opens by itself when no feed failed; otherwise the
  footer has **Show headlines**.
- Cancel sets an atomic flag. curl's progress callback aborts the current transfer, and
  the remaining lines become *skipped*. The index is saved after each source, so
  downloaded articles stay. On app exit, `ui_shutdown` cancels and waits up to 5 s.
- No connection at all is detected before the overlay opens (`platform_connect`), so it
  shows one message.

## PDF export

- `export.c` builds the same block list as the article screen (title, meta, link,
  rule, article picture, text and pictures), paginates it and draws each page through
  two backends: the gfx canvas (preview, scaled into a box) or `pdf.c`.
- Layout for PDFs runs in 1/20 pt units. HarfBuzz positions are unhinted, so widths
  are exact. While a `text_sink_t` is set, `text_draw` hands each glyph (face id, glyph
  id, 26.6 position, size, the characters of its cluster) and each line's logical text
  to the sink instead of rasterizing.
- The PDF font is loaded in the text engine's preview role for the export
  (`text_temp_font_begin`), so the fallback works as on screen. A font file over 8 MB,
  or one that can't be loaded, is replaced by Automatic.
- `pdf.c` embeds each face used as a whole file: TrueType as CIDFontType2/FontFile2,
  CFF OpenType as CIDFontType0/FontFile3 `/OpenType`, Identity-H, `/W` for the glyphs
  used, and a ToUnicode CMap from HarfBuzz clusters. Each line is a `/Span` with
  `/ActualText` (bidi controls removed), so copied Arabic comes out in logical order.
  Synthetic bold uses text render mode 2 with a stroke of 4% of the size.
- Pictures are the stored JPEG files, embedded as they are (DCTDecode); the colour
  space comes from the file's SOF marker. Page streams are Flate-compressed.
- Output: `<storage root>/Articles/<YYYY-MM-DD> <title>.pdf` (`/\:*?"<>|` and control
  characters replaced, title cut to 80 bytes, ` (2)` etc. instead of overwriting).

### Books

- `export_book` writes one PDF: the cover (`export_cover.c`) on page 1, then each
  article from a new page with the article export's options, in a document with
  `book = 1` and `page_base` set, so the footer shows the page number counted from the
  cover (alone, without the total).
- The contents is laid out first (`toc_build`), only to know how many pages it takes:
  the articles' page numbers depend on it. It is drawn after the articles, when their
  pages are known, and `pdf_move_pages` moves its pages to just after the cover. Each
  entry is one `/Link` (`/Dest [page /Fit]`); bookmarks are one level: Contents, then
  every article. Links and bookmarks name pages by their final position.
- Each page's content stream is compressed as the page ends, so a book of 100 articles
  holds one uncompressed page at a time.
- Between articles the progress callback draws on the screen: the PDF sink is unset
  and the temporary font paused (`text_temp_font_pause`), so the dialog uses the app's
  font and none of it reaches the PDF.
- The covers use vector shapes (`pdf_line`, `pdf_polygon`, `pdf_frame`) and, for the
  Picture cover, the first article picture cropped to fill its box (`pdf_clip_begin`);
  without any picture the Block cover is drawn. The book's name is set in the name's
  fonts (Literata, with Rakkas for Arabic). The six previews on Make a book are drawn in
  one font session (`export_cover_previews`).
- Output: `<storage root>/Articles/<book name>.pdf` (same character rules, ` (2)`
  etc. instead of overwriting), with the name as the PDF's title.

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
