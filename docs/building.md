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
| `rssreader/fonts/` | `fonts/` (IBM Plex Sans Arabic + OFL) |
| `rssreader/sources-sample.json` | `packaging/sources-sample.json` |
| `rssreader/cacert.pem` | `assets/cacert.pem` (see TLS notes in architecture.md) |
| `rssreader-pocketbook.zip` | all of the above |

### Linking

The app links dynamically only against libraries that InkView itself needs, so they
are always on the device: `libinkview`, `libfreetype`, `libcurl`, `libz` and libc.
FriBidi and Expat are linked statically, because the firmware doesn't need them and
may not ship them. HarfBuzz and libstdc++ are static too. Check with:

```sh
readelf -d build-arm/rssreader.app | grep NEEDED
```

## PC build and tests

You need the -dev packages of freetype, harfbuzz, fribidi, libpng, expat and libcurl.

```sh
cmake -S . -B build-host && cmake --build build-host -j
(cd build-host && ctest)                 # store, feed, parser, text tests
```

Tools:

| Tool | Purpose |
| --- | --- |
| `refresh_cli <data_dir> [--import URL] [--add NAME URL]` | runs a real refresh on the PC |
| `ui_shots <fonts_dir> <data_dir> <out_dir>` | renders every screen in EN and AR to PNG. Pass a copy of the data dir, because it is modified |
| `feed_dump <file>` / `page_dump <file>` | shows what the feed parser / page extractor sees |
| `render_text <fonts_dir> <out.png>` | Arabic/bidi text rendering test page |

`build-arm/ui_shots_arm`, `refresh_cli_arm` and `render_text_arm` are the same tools
built for the reader's ARM CPU. Run them with
`qemu-arm -L <SDK>/usr/arm-obreey-linux-gnueabi/sysroot`.

Run the tests under AddressSanitizer and UBSan:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan -j && build-asan/test_store && build-asan/test_feed
```

## Screenshots

`screenshots/` is produced by `ui_shots`, using data from a `refresh_cli` run, with
`packaging/sources-sample.json` copied into the data dir.
