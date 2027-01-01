#!/usr/bin/env bash
# Packages one archive per platform from the build-*/ directories (run
# util/build_all.sh first), plus a source archive.  A platform whose build
# directory is missing is skipped.  Usage: util/make_release.sh [version]
set -euo pipefail
cd "$(dirname "$0")/.."
VER="${1:-3.0.3}"
NAME="anetchess_v$VER"
REL="releases/$NAME"
rm -rf "$REL"
mkdir -p "$REL"

package() {
    local platform="$1" dir="$2" bin="$3" strip="$4" ext="$5"
    if [ ! -f "$dir/$bin" ]; then echo "skip $platform (no $dir/$bin)"; return; fi
    local pkg="${NAME}_$platform" out="$REL/${NAME}_$platform"
    mkdir -p "$out/docs"
    cp "$dir/$bin" "$out/"
    if [ "$strip" != - ] && command -v "$strip" >/dev/null 2>&1; then "$strip" "$out/$bin"; fi
    cp docs/*.md "$out/docs/"
    cp README.md install-xtrn.ini FILE_ID.DIZ LICENSE THIRD-PARTY.txt "$out/"
    cp third_party/OpenDoors/LICENSE "$out/docs/OPENDOORS-LICENSE.txt"
    ( cd "$REL" && case "$ext" in
        tar.gz) tar -czf "$pkg.tar.gz" "$pkg" ;;
        zip)    zip -qr "$pkg.zip" "$pkg" ;;
      esac && rm -rf "$pkg" )
    echo "packaged $REL/$pkg.$ext"
}

package linux-x64-static build-static anetchess   strip                       tar.gz
package linux-arm64-pi   build-pi     anetchess   aarch64-linux-gnu-strip     tar.gz
package win64            build-win    anetchess.exe x86_64-w64-mingw32-strip    zip
package win32            build-win32  anetchess.exe i686-w64-mingw32-strip      zip
# These two are built and tested by GitHub (.github/workflows/build.yml), and
# arrive stripped (the macOS one signed): no strip here.  See docs/BUILDING.md.
package freebsd-x64      build-freebsd anetchess  -                           tar.gz
package macos            build-macos  anetchess   -                           tar.gz

# source: everything needed to build, nothing generated (always under anetchess/)
SRC=anetchess
LINK="$(mktemp -d)"
trap 'rm -rf "$LINK"' EXIT
ln -s "$PWD" "$LINK/$SRC"
( OUT="$PWD/$REL/${NAME}_source.zip"; cd "$LINK" && \
  zip -qr "$OUT" "$SRC" \
    -x "$SRC/build*" "$SRC/releases/*" "$SRC/data/*" "$SRC/hub/*" "$SRC/old-src/*" "$SRC/dev/*" "$SRC/saves/*" "$SRC/from-pc/*" "*.cfg" "*/.git/*" "*/__pycache__/*" "$SRC/third_party/OpenDoors/build/*" )
echo "packaged $REL/${NAME}_source.zip"
