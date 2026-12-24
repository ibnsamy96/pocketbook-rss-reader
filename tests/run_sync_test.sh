#!/bin/sh
# Runs test_sync against tests/data served by a local HTTP server (sources
# must be http or https). Usage: run_sync_test.sh <test_sync> <data_dir>
set -e
BIN=$1
DATA=$2
PORT=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1]); s.close()')
python3 -m http.server "$PORT" --bind 127.0.0.1 --directory "$DATA" >/dev/null 2>&1 &
SRV=$!
trap 'kill $SRV 2>/dev/null' EXIT
# Wait until it answers.
i=0
until python3 -c "import urllib.request; urllib.request.urlopen('http://127.0.0.1:$PORT/check.xml')" 2>/dev/null; do
    i=$((i + 1))
    [ $i -gt 50 ] && { echo "server did not start"; exit 1; }
    sleep 0.1
done
"$BIN" "http://127.0.0.1:$PORT"
