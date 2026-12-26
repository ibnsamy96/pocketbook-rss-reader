#!/bin/sh
# Al-Saheefa debug launcher. Use it only when something goes wrong in the app.
# It starts Al-Saheefa as usual; when you close the app, it writes a report
# (Al-Saheefa-debug-report_<date>_<time>.txt) to the main folder of the
# reader's internal memory, then shows where the report is and how to send
# it with a GitHub issue.
APPDIR=$(dirname "$0")
ROOT=${RSSREADER_DEBUG_ROOT:-/mnt/ext1} # the internal memory (a test folder on a PC)
[ -x "$APPDIR/rssreader.app" ] || APPDIR=$ROOT/applications
STAMP=$(date +%Y-%m-%d_%H-%M-%S 2>/dev/null)
[ -n "$STAMP" ] || STAMP=$$
OUT=$ROOT/Al-Saheefa-debug-report_$STAMP.txt
{
    echo "Al-Saheefa debug report"
    echo "Attach this file to a new issue: https://github.com/ibnsamy96/pocketbook-rss-reader/issues/new"
    echo "== date"; date
    echo "== system"; uname -a
    for f in /ebrmain/config/firmware.txt /ebrmain/version /etc/version /proc/version; do
        [ -r "$f" ] && { echo "-- $f"; cat "$f"; }
    done
    echo "== app version"; "$APPDIR/rssreader.app" --version 2>&1
    echo "== files"; ls -la "$APPDIR/rssreader.app" "$APPDIR/rssreader" "$APPDIR/rssreader/fonts" "$APPDIR/rssreader/fonts/brand" "$APPDIR/rssreader/licenses" 2>&1
    echo "== fonts"; ls -la /ebrmain/fonts "$ROOT/system/fonts" /mnt/ext2/system/fonts 2>&1
    echo "== display settings"; grep -i -E "invert|night|dark|theme" "$ROOT/system/config/global.cfg" /ebrmain/config/global.cfg 2>&1 | head -40
    echo "== libraries"
    LD_TRACE_LOADED_OBJECTS=1 "$APPDIR/rssreader.app" 2>&1
    echo "== run"
    "$APPDIR/rssreader.app" 2>&1
    echo "exit code: $?"
    echo "== app log"; cat "$APPDIR/rssreader/run.log" 2>&1
} > "$OUT" 2>&1
sync
# Tell the user where the report is: the app's own screen, or, if the app
# can't start at all, the firmware's message box when it has one.
MARK=/tmp/rssreader-report-shown
rm -f "$MARK"
"$APPDIR/rssreader.app" --report-saved "$OUT"
if [ ! -e "$MARK" ]; then
    if [ -x /ebrmain/bin/dialog ]; then
        /ebrmain/bin/dialog 1 "" "Al-Saheefa debug report saved in the main folder of the internal memory: $(basename "$OUT"). Connect the reader to a computer, copy the file, and attach it to a new issue at github.com/ibnsamy96/pocketbook-rss-reader/issues" "OK"
    fi
fi
rm -f "$MARK"
