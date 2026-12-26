#!/bin/sh
# Publishes a new version as a GitHub Release (see docs/releasing.md).
#
#   scripts/release.sh X.Y.Z [notes-file]
#   scripts/release.sh --publish X.Y.Z notes-file
#
# --publish only creates the GitHub release, for a version whose release
# commit and tag are already pushed (when the publish step failed before).
#
# Checks, sets VERSION, adds the notes to CHANGELOG.md, builds and tests,
# packages dist/, writes dist/update.json, commits, tags, pushes over SSH and
# creates the release with gh. If a push fails it stops: nothing is published
# and the release commit and tag stay local.
set -eu
cd "$(dirname "$0")/.."

die() { echo "release: $*" >&2; exit 1; }

publish() { # version notes-file assets...
    pv=$1 pn=$2
    shift 2
    gh release create "v$pv" --title "v$pv" --notes-file "$pn" --latest --verify-tag \
        dist/al-saheefa-pocketbook.zip dist/al-saheefa-debug.zip dist/update.json "$@"
    gh release view "v$pv" --json url,assets --jq '.url, (.assets[] | "  " + .name)'
}

if [ "${1:-}" = --publish ]; then
    [ $# -eq 3 ] && [ -f "$3" ] || die "usage: scripts/release.sh --publish X.Y.Z notes-file"
    V=$2
    [ "$(cat VERSION)" = "$V" ] || die "VERSION is not $V"
    git merge-base --is-ancestor "v$V" HEAD 2>/dev/null || die "tag v$V is not in this branch"
    # The build must be the tagged one: nothing it is made from changed since.
    git diff --quiet "v$V" HEAD -- src third_party fonts assets packaging cmake CMakeLists.txt VERSION ||
        die "the app's sources changed since v$V: make a new release instead"
    [ -z "$(git status --porcelain)" ] || die "working tree not clean"
    git ls-remote --exit-code --tags origin "refs/tags/v$V" >/dev/null || die "tag v$V is not pushed"
    scripts/package.sh
    # shellcheck disable=SC2046
    publish "$V" "$3" $(python3 scripts/make-manifest.py dist "$V" "$3" build-release/assets)
    exit 0
fi

[ $# -ge 1 ] || die "usage: scripts/release.sh X.Y.Z [notes-file]"
V=$1
NOTES_IN=${2:-}
echo "$V" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || die "bad version '$V' (use X.Y.Z)"
[ -z "$NOTES_IN" ] || [ -f "$NOTES_IN" ] || die "notes file not found: $NOTES_IN"

# ---- checks
[ "$(git rev-parse --abbrev-ref HEAD)" = main ] || die "not on main"
[ -z "$(git status --porcelain)" ] || die "working tree not clean: commit first"
git rev-parse -q --verify "refs/tags/v$V" >/dev/null && die "tag v$V already exists"
case "$(git remote get-url origin)" in
    https:*) die "origin uses HTTPS; this project pushes over SSH only" ;;
esac
command -v gh >/dev/null || die "gh not found"
grep -q "{\"$V\"," src/whatsnew.c ||
    die "src/whatsnew.c has no entry for $V: add its English and Arabic bullets (shown after the update) and commit"
CUR=$(cat VERSION)
LAST_TAG=$(git describe --tags --abbrev=0 --match 'v*' 2>/dev/null || true)
if [ -n "$LAST_TAG" ]; then
    python3 -c "import sys; a=[int(x) for x in sys.argv[1].split('.')]; b=[int(x) for x in sys.argv[2].split('.')]; sys.exit(0 if a>b else 1)" \
        "$V" "${LAST_TAG#v}" || die "$V is not higher than the last release $LAST_TAG"
elif [ "$V" != "$CUR" ]; then
    python3 -c "import sys; a=[int(x) for x in sys.argv[1].split('.')]; b=[int(x) for x in sys.argv[2].split('.')]; sys.exit(0 if a>b else 1)" \
        "$V" "$CUR" || die "$V is lower than VERSION ($CUR)"
fi

# ---- notes
NOTES=$(mktemp)
trap 'rm -f "$NOTES"' EXIT
if [ -n "$NOTES_IN" ]; then
    cat "$NOTES_IN" > "$NOTES"
elif [ -n "$LAST_TAG" ]; then
    git log --no-merges --format='- %s' "$LAST_TAG..HEAD" > "$NOTES"
else
    echo "- First release." > "$NOTES"
fi
[ -s "$NOTES" ] || die "no release notes (and no commits since $LAST_TAG)"

# ---- VERSION and CHANGELOG (undone if anything below fails before the commit)
restore() { git checkout -- VERSION CHANGELOG.md 2>/dev/null || true; rm -f "$NOTES"; }
trap restore EXIT
echo "$V" > VERSION
{
    echo "# Changelog"
    echo
    echo "## $V - $(date +%Y-%m-%d)"
    echo
    cat "$NOTES"
    echo
    [ -f CHANGELOG.md ] && sed '1{/^# Changelog$/d}' CHANGELOG.md | sed '1{/^$/d}'
} > CHANGELOG.md.tmp
mv CHANGELOG.md.tmp CHANGELOG.md

# ---- build, test, package
cmake -S . -B build-host >/dev/null
cmake --build build-host -j"$(nproc)"
(cd build-host && ctest --output-on-failure)
scripts/package.sh
ASSETS=$(python3 scripts/make-manifest.py dist "$V" "$NOTES" build-release/assets)

# ---- commit and tag
git add VERSION CHANGELOG.md
git commit -q -m "Release v$V"
git tag -a "v$V" -F "$NOTES"
trap 'rm -f "$NOTES"' EXIT

# ---- push over SSH; stop if it fails
if ! git push origin main || ! git push origin "v$V"; then
    echo "release: push failed. The release commit and tag v$V are kept locally;" >&2
    echo "release: nothing was published. Push later, then run:" >&2
    echo "release:   scripts/release.sh --publish $V <notes-file>" >&2
    exit 1
fi

# ---- publish
# shellcheck disable=SC2086
publish "$V" "$NOTES" $ASSETS || {
    echo "release: publishing failed. Fix it, then: scripts/release.sh --publish $V <notes-file>" >&2
    exit 1
}
