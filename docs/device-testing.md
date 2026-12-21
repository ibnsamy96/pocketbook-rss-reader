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

## Debugging

- `rssreader-debug.app` is a shell script, so the firmware runs it like any other app.
  It writes `/mnt/ext1/rssreader-debug.txt` with:
  - the kernel and firmware version files,
  - a listing of the app's files,
  - the libraries the app loads (`LD_TRACE_LOADED_OBJECTS=1`, which shows "not found" ones),
  - the app's output and `log.txt`.
- The app writes its stderr to `applications/rssreader/log.txt` on every run. Network
  errors are logged as `net: <url>: curl <code> ...`.
- Startup errors (fonts or data folder) are drawn with the firmware font and stay on
  screen until a key is pressed.
