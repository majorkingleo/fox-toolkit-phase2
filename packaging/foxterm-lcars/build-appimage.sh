#!/bin/sh
# Build the FOXTerm LCARS AppImage.
#
# Runs inside packaging/foxterm-lcars/appimage.Dockerfile with the repository at
# /src.  FOX is compiled twice, once per windowing backend, and the launcher in
# usr/bin selects the matching one at run time.  The build tree lives in /work,
# never in the mounted source tree.
set -eu

cd /src

VERSION=${VERSION:-$(scripts/foxterm-version.sh)}
export VERSION

cleanup() {
  if [ -n "${HOST_UID:-}" ] && [ -n "${HOST_GID:-}" ]; then
    [ -d /src/dist ] && chown -R "$HOST_UID:$HOST_GID" /src/dist
  fi
}
trap cleanup EXIT INT TERM

jobs=$(nproc 2>/dev/null || echo 4)

for platform in wayland x11; do
  echo "== configure FOX ($platform) =="
  cmake -S fox2 -B "/work/build-$platform" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DFOX_PLATFORM="$platform" \
  -DFOXTERM_VERSION="$VERSION" \
    -DFOX_BUILD_TESTS=ON \
    -DFOX_WITH_OPENGL=OFF \
    -DFOX_WITH_JXL=OFF \
    -DFOX_WITH_TIFF=OFF \
    -DFOX_WITH_WEBP=OFF \
    -DFOX_WITH_JP2=OFF \
    -DFOX_WITH_CUPS=OFF \
    -DFOX_STRIP=ON \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
    -DCMAKE_INSTALL_RPATH='$ORIGIN'
  echo "== build foxterm ($platform) =="
  cmake --build "/work/build-$platform" --target foxterm -j "$jobs"
done

echo "== AppDir =="
appdir=/work/AppDir
rm -rf "$appdir"
install -d "$appdir/usr/bin" \
  "$appdir/usr/lib/foxterm-lcars/wayland" \
  "$appdir/usr/lib/foxterm-lcars/x11" \
  "$appdir/usr/share/foxterm" \
  "$appdir/usr/share/applications" \
  "$appdir/usr/share/icons/hicolor/256x256/apps" \
  "$appdir/usr/share/doc/foxterm-lcars"

for platform in wayland x11; do
  cp "/work/build-$platform/bin/foxterm" "$appdir/usr/lib/foxterm-lcars/$platform/foxterm"
  cp -a "/work/build-$platform/lib/libFOX-2.0.so"* "$appdir/usr/lib/foxterm-lcars/$platform/"
  cp fox2/apps/foxterm/foxterm.png fox2/apps/foxterm/foxterm.ico \
    "$appdir/usr/lib/foxterm-lcars/$platform/"
done

cp -a fox2/apps/foxterm/fonts "$appdir/usr/share/foxterm/"
cp fox2/apps/foxterm/foxterm.png "$appdir/usr/share/icons/hicolor/256x256/apps/foxterm-lcars.png"
cp packaging/foxterm-lcars/foxterm-lcars.desktop "$appdir/usr/share/applications/"
install -m 0755 packaging/foxterm-lcars/foxterm-lcars.sh "$appdir/usr/bin/foxterm-lcars"
cp LICENSE README.md "$appdir/usr/share/doc/foxterm-lcars/"

cp "$appdir/usr/share/applications/foxterm-lcars.desktop" "$appdir/"
cp "$appdir/usr/share/icons/hicolor/256x256/apps/foxterm-lcars.png" "$appdir/foxterm-lcars.png"
cp "$appdir/foxterm-lcars.png" "$appdir/.DirIcon"
ln -s usr/bin/foxterm-lcars "$appdir/AppRun"

echo "== appimagetool =="
name="foxterm-lcars-$VERSION-x86_64.AppImage"
out="/src/dist/$name"
mkdir -p /src/dist
rm -f "$out"
ARCH=x86_64 /opt/appimagetool/AppRun --no-appstream "$appdir" "$out"

echo "== done =="
ls -l "$out"

echo "== smoke =="
if FOXTERM_PLATFORM=x11 "$out" --appimage-extract-and-run --version >/tmp/foxterm-version 2>&1; then
  cat /tmp/foxterm-version
else
  echo "error: the AppImage does not run" >&2
  cat /tmp/foxterm-version >&2
  exit 1
fi
