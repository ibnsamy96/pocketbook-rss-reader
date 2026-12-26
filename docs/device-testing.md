# Testing on the device

## Checklist

1. The app opens with "No articles yet". **Settings → Manage sources** lists the two
   default feeds.
2. **Check feeds**: Wi-Fi connects (or a clear "no connection" message appears), each
   source shows "N headlines, M new", and the headlines page opens. Tick a few,
   Download selected: only those appear in the list.
3. Arabic titles are joined properly and read right to left.
4. Open an article and turn pages with keys, taps and swipes. Back returns to the
   same list page. Pictures appear inside the text, and a picture that doesn't fit
   starts the next page.
5. Switch the language to العربية: everything mirrors, and the page keys turn the other way.
6. **Menu key**: from an article, the share panel, Settings → Manage sources → a
   source, and the Add sources page, it goes straight back to the list.
7. **Read marks**: Mark read in the article header, the Mark as read button on the last
   page, and Select → Mark read / Mark unread in the list. Read articles show a gray
   title and a check mark.
8. **Delete articles**: Select, tick two, Delete, confirm. Check feeds, and check they
   are not offered again.
9. **Manage sources**: tick two sources, delete them, and check their articles are gone.
   Open a source, rename it, and check the list shows the new name.
10. **Export**: Cancel saves nothing. Export as OPML, then as JSON, and check
    `Al-Saheefa-sources-<date>.opml` and `.json` in the main folder over USB. Each tag
    is a folder in the OPML file.
11. **Add → Import a JSON file → sources-sample.json**: new sources are added and
    duplicates are skipped. Then **Import an OPML file** with a file exported from
    another feed reader, with folders: Cancel adds nothing, Yes adds the feeds with
    their folders as tags (Settings → Tags), and importing it again skips them all.
12. **Update from 2.0.0 with a synced sources file**: its sources are still there, as
    your own (a source's details no longer say where it came from), and Add sources
    no longer offers Sync with sources files.
13. **Check feeds overlay**: each line goes from Waiting to Loading feed to its headline
    count, and while downloading to "N of M", without the whole screen flashing. Tap
    **Cancel** during a download: it stops within a second
    or two, the rest shows Skipped, and the downloaded articles are in the list after
    **Close**. Add a source with a wrong link (for example `https://feed.invalid/rss`)
    and check it fails with "Can't reach resource" while the others succeed (the
    headlines page then waits for **Show headlines**). Check feeds with Wi-Fi off and check there is one "No internet connection" message.
14. **Fonts**: Settings → Font lists the reader's fonts. Copy a `.ttf` into
    `system/fonts` over USB, open the list again (or tap Rescan), choose it, and check
    the whole app uses it. With an English-only font, Arabic text still shows joined
    letters (drawn with the Automatic font). The Font list's first row is
    "Automatic" with the font it picked.
15. **Search**: search an English word in capitals, and an Arabic word without hamza
    (ايران finds إيران). Open a result and go back.
16. **Share**: open an article, tap Share, and scan the QR code with a phone camera.
17. **Export PDF**: from Share, try each template and color and a different font; the
    preview follows. Export, tap **Open** in the "Saved" message, and check Arabic is
    joined and right to left and the pictures are there. Within a few seconds the file
    should also be in the Library (`Articles` folder), without a restart (item 43).
    Copy the file to a computer and check the text can be selected and searched.
18. **Updates** (needs a newer release, and the repository public): Settings shows the
    version. **Check for updates** shows what's new; **Later** closes it. **Update**
    shows a bar with the megabytes downloaded, then an installing bar with the "don't
    close the app" note, then "Version X is installed"; the app closes by itself after
    about 8 seconds, or at once on OK. Open it again: Settings shows the
    new version, and your sources, articles and settings are still there. With Wi-Fi
    off, or while the repository is private, the check says it can't reach the update
    server, and nothing changes.
19. **Library**: after downloading articles, the downloaded articles and their pictures
    are not in the Library. Turn on **Show downloaded articles in the Library**: they
    appear after a few seconds (the app asks the reader to scan the Library, item 43).
    Turn it off again: they disappear. Articles still open with their pictures in the app either way.
20. **Guide**: on a fresh install (no `applications/rssreader/settings.json`, no
    articles) the guide opens by itself: a welcome card with the name (Al-Saheefa and
    الصحيفة, in their fonts) and Skip, then the buttons, then a card. After the first download,
    Settings → **How to use** shows 4 steps whose boxes point at the real buttons; tap
    anywhere, the page keys or swipe to go on; Back or Skip closes it. It doesn't open
    again on the next start.
21. **What's new**: update from an older version (Settings → Check for updates, or the
    zip). The first start after it shows "What's new in version X" once; the next start
    doesn't.
22. **Debug report**: open **Al-Saheefa debug** (**rssreader-debug** until the reader
    restarts), close the app: the "Debug report" screen shows
    `Al-Saheefa-debug-report_<date>_<time>.txt`; the file is at the top of
    the drive over USB. The QR code opens the new-issue page. Close or Back leaves.

23. **Filters**: tap the funnel, choose Unread and one source, Apply: only that
    source's unread articles show, the funnel is filled and the × is there. Restart
    the app: the same filters are on. Tap × : every article shows again. Open the
    panel, change things, press Back: nothing changes.
24. **Delete sources**: Manage sources shows no boxes. Delete → boxes and Select all;
    Back leaves that mode. Delete one source with **Delete, keep articles**: you are
    back on the sources page, and its articles are still in the list after a
    check and a restart. The funnel panel lists it as a deleted source.
25. **Arabic arrows**: in Arabic, Back is at the top right with its arrow pointing
    right; the Font row and the source rows have arrows pointing left.
26. **Reading time**: cards show "N min"; the article page shows the word count and
    the reading time.

27. **Headlines page**: New headlines come first with a **New** tag. Skip some, Back,
    Check feeds again: they are offered again without the tag. Tick a source's gray row:
    all of it is ticked. Search a word: only matching headlines show, and Select all
    ticks only those. Back with ticks asks first.
28. **Suggested words**: add a word in Settings → Suggested words that appears in a
    current headline. Check feeds: it has the bar, star and bold title. Switch to
    "Highlight and tick": it starts ticked.
29. **Turn a source off**: tap its switch in Manage sources. It turns gray with "Off",
    Check feeds skips it, its articles stay, and the funnel panel marks it "turned off".
30. **Update cleanup**: after updating from 1.7.x, `applications/rssreader/` has no
    `NOTICES`, `fonts/OFL.txt`, `LICENSE.txt` or `log.txt`, and has `licenses/` with
    `LICENSE`, `NOTICES` and `OFL-IBM-Plex-Sans-Arabic`. The Library lists none of them.
    Settings → About & help → Licenses opens each one.
31. **Selecting text** (can't be checked on the PC): hold a word in an English and an
    Arabic article. The word turns black with two handles. Drag across lines: the
    selection follows the finger without long delays, and the grays come back on
    release. Holding near a handle moves that end. A quick tap still turns the page.
32. **Highlights and notes**: Highlight, then Note (type a note): the bands and the note
    mark show, the header has a notes count, and the list row says "2 marked". Tap a
    highlight: its card. Share as QR: scan it with a phone. Delete the article: Notes
    still lists both, marked "Deleted article".
33. **Notes export**: export as PDF, text and Markdown. The files are in `Articles`;
    the PDF opens in the reader, the others on a computer.
34. **Follow device**: turn on the reader's dark (inverted) mode, then open the app with
    Appearance on Follow device: it is dark. The debug report lists the config keys read.
35. **Zen**: the full-screen button hides the bars; pages still turn by tap, swipe and
    keys; the × brings them back, and the choice is kept after a restart.
36. **Reading position**: leave an article on page 3, open it again: page 3 with
    "Continuing from N%". Change the text size and reopen: the same text.
37. **Debug app updates**: on a reader without `rssreader-debug.app`, update: it is not
    added. With it installed, it is updated.
38. **Tags**: make three tags with different colors. Each color's pattern is different,
    and the names are readable. Rename one, then try a name already used (refused, also
    in other case). Restart the app: the tags, their colors and the articles' tags are kept.
39. **Tag articles**: in an article, tap **+ Tag** and tick two tags: the chips show
    under the title, and in the list row. Select three articles → **Tag**: a tag only
    some have shows a dash; tap it: all three have it.
40. **A source's tag**: give a source with articles a tag → the question → **Only new
    ones**: the old articles have no tag. Check feeds and download from that source: the
    new ones have the tag. Choose another tag → **Tag them too**: all of them have it.
41. **Tag filter**: Filters → tap a tag → Apply: only articles with that tag, and the
    count at the top. Add **No tag**: untagged ones too. Delete the tag: it leaves the
    filter and the articles.
42. **Color reader** (if one is available): the tag swatches are in color, everywhere
    (Tags page, editor, chips, filters). `run.log` shows "depth" more than 8. On the 632
    it shows depth 8 and the swatches are gray patterns.
43. **Library scan without a restart**: export a PDF, close the message, press Home and
    open the Library: within a few seconds the PDF is in `Articles`. Then in the app turn
    **Show downloaded articles in the Library** on: the articles appear in the Library
    without a restart; turn it off: they go away. `run.log` shows "library scan
    requested, rc 0" (a negative rc means the request couldn't be sent). Notes export
    asks for the same scan.
44. **Saved in the background**: read an article to page 4, press Home (the app goes to
    the background), then hold the power button and restart the reader. Open the app and
    the article: page 4, and Statistics counts the reading time.
45. **Maximum articles**: give a source with many articles a maximum of 5 (Manage
    sources → the source → Maximum articles). The question says how many are over;
    **Later**, then Check feeds: the headlines page offers at most 5 from it, and after
    the download only the 5 newest stay, plus starred ones and ones with a tag you
    added. **Delete now** deletes them at once. Their notes stay in Notes. Manage
    sources shows "Max 5". Leave it empty: "No limit".
46. **Tags you add keep articles**: give the source a tag (Only new ones), Check feeds;
    on one of its new articles add another tag with **+ Tag**. With a maximum that
    leaves out older articles, the hand-tagged one stays, the one with only the
    source's tag doesn't.
47. **Download again**: delete an article that has a highlight. In Notes, open the
    highlight: **Download again** and **Link as QR** are there. Link as QR: scan the
    link with a phone. Download again (Wi-Fi on): the article opens at the highlight,
    with the band in place. With Wi-Fi off: "No internet connection".
48. **Damaged data**: copy `sources.json` to a computer, then write a few random
    characters over the reader's `sources.json` and delete `sources.json.bak`. Open the
    app: a message says the data couldn't be read and was renamed `.broken`; nothing
    is deleted. Put the copy back to recover.
49. **The name**: the home page's header is **Al-Saheefa** in Literata (English) or
    **الصحيفة** in Rakkas (Arabic), never boxes. About & help shows both names between
    rules; **What is Al-Saheefa?** turns its pages with the keys, a swipe and the arrows,
    in both languages, and no newspaper's entry is split across two pages. Licenses
    lists Literata and Rakkas, and their texts open.
50. **The name in Applications**: with the reader in English, open the app once, then
    restart the reader: Applications shows **Al-Saheefa** (and **Al-Saheefa debug** when
    the debug app is installed). `system/language/en.txt` has the four `@Rssreader…`
    lines and nothing else of the file changed; `run.log` has
    `app label for language en: …; the reader shows "Al-Saheefa"`. Switch the reader to
    Arabic, open the app, restart: **الصحيفة**. Delete the lines (or the file if the app
    made it) and restart: back to "Rssreader" until the app runs again.
51. **PDF header, footer and highlights**: highlight two sentences of an article, one
    with a note. In Export PDF, open **Header, footer and highlights**, tick every row and
    choose **With notes**. The preview turns its pages with the arrows, the page keys and
    a swipe; page 2 has the header. Export and open the PDF: no header on page 1; the
    footer on every page; the highlights marked; the note's number in the margin, at the
    end of its highlight's last line; the notes listed after the article. Do the same
    with an Arabic article: the header and footer mirror and the numbers are on the left.
52. **Books**: in select mode, tap **Book** with nothing ticked (it asks you to select
    articles first). Tick three articles, one Arabic, and tap **Book**: the covers show
    the book's name and articles, the suggestions fill the name, and the pen opens the
    keyboard. Choose each cover in turn (Picture with articles that have no picture says
    so). **Article pages** opens the export choices with **Done**. **Make book**: the
    progress counts the articles in the app's font; open the book: the cover, then
    Contents on page 2, whose titles open their articles; the footer's page numbers match
    the reader's; the reader's Contents lists Contents and the three articles. The book is
    in the Library after a few seconds, under its name.

## Debugging

- `rssreader-debug.app` is a shell script, so the firmware runs it like any other app.
  It runs the app as usual, and after it closes writes
  `/mnt/ext1/Al-Saheefa-debug-report_<date>_<time>.txt` (`RSS-Reader-debug-report_…`
  before 2.0.0) with:
  - the app version (`rssreader.app --version`),
  - the kernel and firmware version files,
  - a listing of the app's files,
  - the libraries the app loads (`LD_TRACE_LOADED_OBJECTS=1`, which shows "not found" ones),
  - the app's output and `run.log`.

  Then it runs `rssreader.app --report-saved <file>`, which only shows the "Debug report"
  screen: the file name, where it is, how to attach it to a GitHub issue, and a QR code
  of the new-issue page. That run doesn't touch `run.log`. If the app can't start at
  all (the screen never created `/tmp/rssreader-report-shown`), the script falls back to
  the firmware's `/ebrmain/bin/dialog` when it exists.
  `RSSREADER_DEBUG_ROOT=<folder>` makes the script write to a test folder instead of
  `/mnt/ext1`.
- The app writes its stderr to `applications/rssreader/run.log` on every run (`.log` so the
  reader's library doesn't list it; versions up to 1.2.0 wrote `log.txt`, which the app now deletes). Network
  errors are logged as `net: <url>: curl <code> ...`. A saved font that can't be loaded
  is logged as well (the app then uses the built-in font).
- Startup errors (fonts or data folder) are drawn with the firmware font and stay on
  screen until a key is pressed.
