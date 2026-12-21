# Testing on the device

## Checklist

1. The app opens with "No articles yet". **Manage** lists the two default feeds.
2. **Refresh**: Wi-Fi connects (or a clear "no connection" message appears), progress
   is shown, and articles appear.
3. Arabic titles are joined properly and read right to left.
4. Open an article and turn pages with keys, taps and swipes. Back returns to the
   same list page.
5. Switch the language to العربية: everything mirrors, and the page keys turn the other way.
6. **Manage**: tick two sources, delete them, and check their articles are gone. Open a
   source, rename it, and check the list shows the new name.
7. **Export**, then check `rssreader-sources-<date>.json` in the main folder over USB.
8. **Import → Choose file → sources-sample.json**: new sources are added and
   duplicates are skipped.
9. **Import** with `file:///mnt/ext1/rssreader-sources-<date>.json`: the sources
   become synced. Edit the file over USB, Refresh, and check the changes appear.
10. **Refresh overlay**: each line goes from Waiting to Loading feed to "N of M" without
    the whole screen flashing. Tap **Cancel** during a refresh: it stops within a second
    or two, the rest shows Skipped, and the downloaded articles are in the list after
    **Close**. Add a source with a wrong link (for example `https://example.com/nofeed`)
    and check it fails with a reason while the others succeed. Refresh with Wi-Fi off and
    check there is one "No internet connection" message.
11. **Fonts**: Settings → Font lists the reader's fonts. Copy a `.ttf` into
    `system/fonts` over USB, open the list again (or tap Rescan), choose it, and check
    the whole app uses it. With an English-only font, Arabic text still shows joined
    letters (drawn with the built-in font).
12. **Search**: search an English word in capitals, and an Arabic word without hamza
    (ايران finds إيران). Open a result and go back.
13. **Share**: open an article, tap Share, and scan the QR code with a phone camera.

## Debugging

- `rssreader-debug.app` is a shell script, so the firmware runs it like any other app.
  It writes `/mnt/ext1/rssreader-debug.txt` with:
  - the kernel and firmware version files,
  - a listing of the app's files,
  - the libraries the app loads (`LD_TRACE_LOADED_OBJECTS=1`, which shows "not found" ones),
  - the app's output and `log.txt`.
- The app writes its stderr to `applications/rssreader/log.txt` on every run. Network
  errors are logged as `net: <url>: curl <code> ...`. A saved font that can't be loaded
  is logged as well (the app then uses the built-in font).
- Startup errors (fonts or data folder) are drawn with the firmware font and stay on
  screen until a key is pressed.
