# Building

## Device app

Requirements (host): Linux, `podman`, `cmake`, a C compiler, `python3`.

1. Get the PocketBook SDK (B288 platform, SDK 6.5):
   ```sh
   git clone --depth 1 --branch 6.5 --filter=blob:none --sparse \
       https://github.com/pocketbook/SDK_6.3.0.git ~/pocketbook-sdk/sdk-6.5
   cd ~/pocketbook-sdk/sdk-6.5 && git sparse-checkout set SDK-B288
   ```
2. Fetch HarfBuzz. The SDK has no text shaper, so HarfBuzz is compiled into the app:
   ```sh
   scripts/fetch-deps.sh
   ```
3. Build and package:
   ```sh
   scripts/package.sh
   ```

The SDK's compiler needs old host libraries (libtinfo5, libmpfr4), so builds run inside
an Ubuntu 22.04 container (`docker/Containerfile`, image `pbrss-build`, created
automatically).

- `scripts/build-device.sh` only builds, into `build-arm/`.
- Set `PB_SDK=/path/to/SDK-B288` if the SDK is somewhere else.

### Package contents (`dist/`)

| Path | Source |
| --- | --- |
| `rssreader.app` | stripped `build-arm/rssreader.app` |
| `rssreader-debug.app` | `packaging/rssreader-debug.app` (shell script) |
| `rssreader/fonts/IBMPlexSansArabic-*.ttf` | `fonts/` (the app's font) |
| `rssreader/licenses/LICENSE` | `LICENSE` (the app's MIT license) |
| `rssreader/licenses/NOTICES` | `packaging/NOTICES` (notices of the libraries built into the app) |
| `rssreader/licenses/OFL-IBM-Plex-Sans-Arabic` | `fonts/OFL.txt` (the font's license) |
| `rssreader/fonts/brand/Literata36pt-Bold.ttf`, `Rakkas-Regular.ttf` | `fonts/brand/` (the fonts of the app's name) |
| `rssreader/licenses/OFL-Literata`, `OFL-Rakkas` | `fonts/brand/OFL-Literata.txt`, `OFL-Rakkas.txt` |
| `rssreader/sources-sample.json` | `packaging/sources-sample.json` |
| `rssreader/cacert.pem` | `assets/cacert.pem` (see TLS notes in architecture.md) |
| `al-saheefa-pocketbook.zip` | all of the above (`rssreader-pocketbook.zip` before 2.0.0) |

The license files have no extension on purpose: the reader's Library lists files by
extension (`.txt`, `.pdf`, `.jpg`…), and the app shows the licenses itself (About & help
→ Licenses). `package.sh` stops if anything it installs has an extension the Library
reads.

### Linking

The app links dynamically only against libraries that InkView itself needs, so they
are always on the device: `libinkview`, `libfreetype`, `libcurl`, `libz`, and libc with `libpthread`.
FriBidi and Expat are linked statically, because the firmware doesn't need them and
may not ship them. HarfBuzz and libstdc++ are static too. Check with:

```sh
readelf -d build-arm/rssreader.app | grep NEEDED
```

## PC build and tests

You need the -dev packages of freetype, harfbuzz, fribidi, libpng, expat and libcurl.

```sh
cmake -S . -B build-host && cmake --build build-host -j
(cd build-host && ctest)                 # store, feed (parser), text (with the EN/AR strings check), data (stars, notes, tags, maximum), sync (two-step check and downloading again, against tests/data served by a local python3 http.server), applabel (the name on the Applications screen), srcfile (JSON and OPML sources files), export (article PDFs with a header, footer, highlights and notes, and books with every cover, in English and Arabic; their text is checked with pdftotext and pdfinfo from poppler-utils when installed, and the books' structure, bookmarks and contents links with qpdf when installed)
```

Tools:

| Tool | Purpose |
| --- | --- |
| `refresh_cli <data_dir> [--import FILE] [--add NAME URL] [--cancel-after S]` | runs a real check and download of everything on the PC and prints every overlay line (state, counts, reason); `--import` first adds the sources of a JSON or OPML file (folders become tags); `--cancel-after` presses Cancel from another thread |
| `update_cli <releases-url> <apps_dir> [version]` | runs the in-app update against a release server (see releasing.md) |
| `ui_shots <fonts_dir> <data_dir> <out_dir> [live_dir]` | renders every screen in EN and AR to PNG, including the font list (using `/usr/share/fonts/truetype/dejavu` as the reader's fonts), search, share, select mode, an article with pictures, the Add sources page, the PDF export screen, Make a book (it saves a book into `<data_dir>/Articles`), the Check feeds overlay in every state, and the headlines page. It also writes sample PDFs (every template, every theme) into `<data_dir>/Articles`. Pass a copy of the data dir, because it is modified. With `live_dir`, it also taps Check feeds for real on that data dir and saves the overlay |
| `feed_dump <file>` / `page_dump <file>` | shows what the feed parser / page extractor sees |
| `render_text <fonts_dir> <out.png> [font.ttf [bold.ttf]]` | Arabic/bidi text rendering test page; `fonts_dir` stands in for the reader's font folder (Automatic is picked from it); with a font file, shows fallback to Automatic |

`build-arm/ui_shots_arm`, `refresh_cli_arm`, `update_cli_arm` and `render_text_arm` are the same tools
built for the reader's ARM CPU. Run them with
`qemu-arm -L <SDK>/usr/arm-obreey-linux-gnueabi/sysroot`.

Run the tests under AddressSanitizer and UBSan:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan -j && build-asan/test_store && build-asan/test_feed && build-asan/test_text && \
  build-asan/test_data && build-asan/test_applabel && build-asan/test_srcfile && \
  sh tests/run_sync_test.sh build-asan/test_sync tests/data && sh tests/run_export_test.sh build-asan/test_export
```

Checking and downloading run in a thread on the device. To check the cancel path for races, build
`refresh_cli` with `-fsanitize=thread` the same way and run it with `--cancel-after`.

To test every failure reason, serve feeds that return 404, 500, an HTML page, a reply
slower than the timeout, plus a refused port and an unknown host, and run `refresh_cli`
with `--import` and a sources file (JSON or OPML) that lists them.

## Screenshots

`screenshots/` is produced by `ui_shots` from made-up demo articles, never real news:
nine short stories about tech, sports and science, each in English and Arabic, with
made-up sources and grayscale drawings. English screenshots show only the English
articles and Arabic screenshots only the Arabic ones. The demo lives in:

| Path | What |
| --- | --- |
| `scripts/demo_stories.py` | the stories, sources and dates (edit these) |
| `scripts/demo-content.py` | writes the feeds and article pages into `screenshots/demo/` |
| `scripts/demo-images.mjs` | draws the pictures into `screenshots/demo/img/` (needs `sharp`, for example from the website repo: `node scripts/demo-images.mjs ../pocketbook-rss-reader-site/node_modules`) |
| `scripts/make-demo-data.sh <dir>` | serves `screenshots/demo/` on a local port and downloads it with `refresh_cli` into `<dir>/en` and `<dir>/ar`, then swaps the local address for made-up site names |

```sh
scripts/make-demo-data.sh /tmp/shots-data   # a new folder
```

`ui_shots` uses `<data_dir>/en` for the English screens and `<data_dir>/ar` for the Arabic
ones when both exist (a single data folder still works, for other data).

Then `scripts/update-screenshots.sh /tmp/shots-data` runs `ui_shots` on a copy of it and
copies the images the README uses into `screenshots/`. `screenshots/map.txt` says which
`ui_shots` image each README file comes from (by name, without its number, so new
scenes don't break it). Look at the changed images before committing.

## Checking PDFs

`ui_shots` writes sample PDFs. With `poppler-utils` and `qpdf` installed:

```sh
qpdf --check file.pdf                 # structure, xref, streams
pdftoppm -r 80 -png file.pdf page     # render the pages to look at them
pdftotext file.pdf -                  # the text must come out in reading order
pdffonts file.pdf                     # every font embedded, Identity-H, ToUnicode
```
