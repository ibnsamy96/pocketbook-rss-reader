#!/bin/sh
# Runs test_export, then checks the text of the PDFs it wrote with pdftotext
# and pdfinfo (poppler-utils), when they are installed.
# Usage: run_export_test.sh <test_export>
OUT=$("$1")
rc=$?
echo "$OUT"
[ "$rc" -eq 0 ] || exit "$rc"
if ! command -v pdftotext >/dev/null 2>&1 || ! command -v pdfinfo >/dev/null 2>&1; then
    echo "no pdftotext or pdfinfo: the PDFs' text is not checked"
    exit 0
fi

path() { echo "$OUT" | sed -n "s/^$1=//p"; }
pages() { pdfinfo "$(path "$1")" | sed -n 's/^Pages: *//p'; }
text() { pdftotext -f "$2" -l "$3" -layout "$(path "$1")" -; }
fail=0
has() { # <pdf> <first page> <last page> <text>
    text "$1" "$2" "$3" | grep -qF -- "$4" || { echo "FAIL: $1, pages $2-$3, has no \"$4\""; fail=1; }
}
lacks() {
    if text "$1" "$2" "$3" | grep -qF -- "$4"; then
        echo "FAIL: $1, pages $2-$3, has \"$4\""
        fail=1
    fi
}

n=$(pages full)
[ "${n:-0}" -ge 3 ] || { echo "FAIL: full has ${n:-no} pages"; fail=1; }
# Header from page 2: title, source and date.
has full 2 2 "A quiet morning at the harbour"
has full 2 2 "Field & Lab"
has full 2 2 "2 Jan 2027"
# Footer on every page: the app, the site, the page number.
has full 1 1 "Al-Saheefa"
has full 1 1 "field-and-lab.example"
has full 1 1 "1 / $n"
has full "$n" "$n" "$n / $n"
# The notes after the article, numbered in text order.
has full "$n" "$n" "Notes"
has full 1 "$n" "1. “Paragraph 2 is about the night ferry”"
has full 1 "$n" "Ask about the ferry times"
has full 1 "$n" "2. “Paragraph 5 is about the old crane”"
has full 1 "$n" "Photograph the crane"

p=$(pages plain)
lacks plain 1 "$p" "Al-Saheefa"
lacks plain 2 "$p" "Field & Lab"
lacks plain 1 "$p" "Ask about the ferry times"
has plain 2 2 "2 / $p"

h=$(pages highlights)
has highlights 2 2 "A quiet morning at the harbour"
lacks highlights 1 "$h" "1 / $h"
lacks highlights 1 "$h" "Photograph the crane"

has arabic 1 1 "Al-Saheefa"
has arabic 1 1 "mukhtabar.example"

# Books: the cover, the contents on page 2, each article from a new page
# with the page numbers counted from the cover; nothing of the progress.
for c in front frame block minimal pattern picture arabic again; do
    b=$(pages "book_$c")
    [ "${b:-0}" -ge 5 ] || { echo "FAIL: book_$c has ${b:-no} pages"; fail=1; }
done
b=$(pages book_front)
has book_front 1 1 "Harbour reading"
has book_front 2 2 "Contents"
has book_front 2 2 "A quiet morning at the harbour"
has book_front 2 2 "A walk along the canal"
has book_front 3 3 "A quiet morning at the"
has book_front 3 3 "Al-Saheefa"
lacks book_front 1 "$b" "Article 1 of 3"
lacks book_front 3 3 "3 / "
if command -v qpdf >/dev/null 2>&1; then
    # Bookmarks: Contents, then each article; the contents' links go to the
    # same pages, which are the numbers it shows.
    qpdf --json --json-key=outlines --json-key=pages --json-key=qpdf "$(path book_front)" |
        python3 -c '
import json, sys
j = json.load(sys.stdin)
objs = j["qpdf"][1]
pages = [p["object"] for p in j["pages"]]
pos = {ref: i + 1 for i, ref in enumerate(pages)}
marks = [(o["title"], o["destpageposfrom1"]) for o in j["outlines"]]
links = []
for a in objs.get("obj:" + pages[1], {}).get("value", {}).get("/Annots", []):
    links.append(pos.get(objs["obj:" + a]["value"]["/Dest"][0]))
ok = len(marks) == 4 and marks[0][1] == 2 and marks[1] == ("A quiet morning at the harbour", 3)
ok = ok and links == [m[1] for m in marks[1:]]
print("bookmarks", marks, "links", links)
sys.exit(0 if ok else 1)' || { echo "FAIL: book_front bookmarks or links"; fail=1; }
    for c in front frame block minimal pattern picture arabic again; do
        qpdf --check "$(path "book_$c")" >/dev/null 2>&1 || { echo "FAIL: qpdf --check book_$c"; fail=1; }
    done
fi

# The data folder the test made (…/Articles/x.pdf).
[ -n "$KEEP_PDFS" ] || rm -rf "$(dirname "$(dirname "$(path full)")")"
exit "$fail"
