#!/bin/sh
# Debug launcher: runs RSS Reader and writes a report to rssreader-debug.txt
# at the top of the reader's storage. Delete this file when not needed.
APPDIR=$(dirname "$0")
[ -x "$APPDIR/rssreader.app" ] || APPDIR=/mnt/ext1/applications
OUT=/mnt/ext1/rssreader-debug.txt
{
    echo "== date"; date
    echo "== system"; uname -a
    for f in /ebrmain/config/firmware.txt /ebrmain/version /etc/version /proc/version; do
        [ -r "$f" ] && { echo "-- $f"; cat "$f"; }
    done
    echo "== app version"; "$APPDIR/rssreader.app" --version 2>&1
    echo "== files"; ls -la "$APPDIR/rssreader.app" "$APPDIR/rssreader" "$APPDIR/rssreader/fonts" 2>&1
    echo "== libraries"
    LD_TRACE_LOADED_OBJECTS=1 "$APPDIR/rssreader.app" 2>&1
    echo "== run"
    "$APPDIR/rssreader.app" 2>&1
    echo "exit code: $?"
    echo "== app log"; cat "$APPDIR/rssreader/log.txt" 2>&1
} > "$OUT" 2>&1
sync
