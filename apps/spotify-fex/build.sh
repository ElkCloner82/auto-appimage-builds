#!/bin/bash
# Build dist/Spotify-FEX-<version>-aarch64.AppImage. Spotify itself is not put inside:
# the version and checksum are recorded, and the AppImage downloads it on first run.
# Settings (environment):
#   CHANNEL  Spotify apt channel, default testing (the one this was tested with)
#   LIBDIR   folder of x86-64 appindicator/dbusmenu .so files; default: apt-get download
#   RUNTIME  AppImage runtime-aarch64; default: ./runtime-aarch64
#   CC, LD   x86-64 compiler and linker
set -euo pipefail
ROOT="$(dirname "$(readlink -f "$0")")"
CHANNEL="${CHANNEL:-testing}"
RUNTIME="${RUNTIME:-$ROOT/runtime-aarch64}"
if [ "$(uname -m)" = x86_64 ]; then CC="${CC:-gcc}"; LD="${LD:-ld}"
else CC="${CC:-x86_64-linux-gnu-gcc}"; LD="${LD:-x86_64-linux-gnu-ld}"; fi
[ -f "$RUNTIME" ] || { echo "missing AppImage runtime: $RUNTIME" >&2; exit 1; }

WORK="$ROOT/work"; APPDIR="$WORK/AppDir"; OUT="$ROOT/dist"
rm -rf "$WORK" "$OUT"; mkdir -p "$APPDIR/usr/lib/x86_64" "$APPDIR/usr/share/doc" "$OUT"

index="$(curl -fsSL "https://repository.spotify.com/dists/$CHANNEL/non-free/binary-amd64/Packages")"
entry="$(awk -v RS= '/(^|\n)Package: spotify-client(\n|$)/' <<<"$index")"
field() { awk -v k="$1:" '$1==k{print $2}' <<<"$entry"; }
version="$(field Version)"; version="${version#*:}"
file="$(field Filename)"; sum="$(field SHA256)"
# These end up in a file the AppImage sources, so accept plain characters only.
for v in "$version" "$file" "$sum" "$CHANNEL"; do
  [[ "$v" =~ ^[A-Za-z0-9._/+~-]+$ ]] || { echo "unexpected package index for $CHANNEL" >&2; exit 1; }
done
printf 'VERSION=%s\nCHANNEL=%s\nFILE=%s\nSHA256=%s\n' "$version" "$CHANNEL" "$file" "$sum" > "$APPDIR/spotify.pin"

if [ -z "${LIBDIR:-}" ]; then
  mkdir -p "$WORK/libs/root"
  (cd "$WORK/libs" && apt-get download libayatana-appindicator3-1 libayatana-ido3-0.4-0 \
     libayatana-indicator3-7 libdbusmenu-glib4 libdbusmenu-gtk3-4)
  for p in "$WORK"/libs/*.deb; do dpkg-deb -x "$p" "$WORK/libs/root"; done
  LIBDIR="$WORK/libs/root/usr/lib/x86_64-linux-gnu"
  cp -a "$WORK/libs/root/usr/share/doc/." "$APPDIR/usr/share/doc/" # their licenses
fi
cp -a "$LIBDIR"/*.so* "$APPDIR/usr/lib/x86_64/"

$CC -c -fPIC -fno-stack-protector -fno-builtin -O1 "$ROOT/src/spotifyfix.c" -o "$WORK/spotifyfix.o"
$LD -shared "$WORK/spotifyfix.o" -o "$APPDIR/usr/lib/spotifyfix.so"

install -m755 "$ROOT/appimage/AppRun" "$APPDIR/AppRun"
cp "$ROOT/appimage/spotify-fex.desktop" "$ROOT/appimage/spotify-fex.svg" "$APPDIR/"
ln -s spotify-fex.svg "$APPDIR/.DirIcon"

image="$OUT/Spotify-FEX-$version-aarch64.AppImage"
mksquashfs "$APPDIR" "$WORK/app.squashfs" -root-owned -noappend -comp zstd -quiet -no-progress
cat "$RUNTIME" "$WORK/app.squashfs" > "$image"
chmod +x "$image"
(cd "$OUT" && sha256sum "${image##*/}" > SHA256SUMS && echo "$version" > VERSION)
echo "Built $image"
