#!/bin/sh
# Build the FOXTerm LCARS Windows zip with MinGW-w64.
#
# Runs inside packaging/foxterm-lcars/fedora-win64.Dockerfile with the source at
# /src.  FOX and FOXTerm are cross-compiled, the MinGW runtime DLLs are copied
# next to the executable, and the result is written to dist/.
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
sysroot=/usr/x86_64-w64-mingw32/sys-root/mingw

echo "== configure FOX (win32) =="
cmake -S fox2 -B /work/build-win32 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/src/packaging/foxterm-lcars/toolchain-mingw-w64.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DFOX_PLATFORM=win32 \
  -DFOXTERM_VERSION="$VERSION" \
  -DFOX_BUILD_TESTS=ON \
  -DFOX_WITH_OPENGL=OFF \
  -DFOX_WITH_JXL=OFF \
  -DFOX_WITH_TIFF=OFF \
  -DFOX_WITH_WEBP=OFF \
  -DFOX_WITH_JP2=OFF \
  -DFOX_WITH_CUPS=OFF \
  -DFOX_STRIP=ON

echo "== host reswrap =="
# FOX's CMake runs its own reswrap target to generate the library icon table;
# in a cross build that target is a Windows executable the host cannot run.
# Build the cross target for the dependency edge, then replace it with the same
# source compiled by the host compiler.
cmake --build /work/build-win32 --target reswrap -j "$jobs"
mkdir -p /work/build-win32/host
"${CXX:-g++}" -O2 -o /work/build-win32/host/reswrap /src/fox2/utils/reswrap.cpp
replaced=0
for candidate in /work/build-win32/bin/reswrap.exe \
                 /work/build-win32/utils/reswrap.exe \
                 /work/build-win32/utils/reswrap; do
  if [ -e "$candidate" ]; then
    cp -f /work/build-win32/host/reswrap "$candidate"
    replaced=$((replaced + 1))
  fi
done
[ "$replaced" -gt 0 ] || { echo "error: no reswrap output to replace" >&2; exit 1; }

echo "== build foxterm =="
cmake --build /work/build-win32 --target foxterm -j "$jobs"

stage="/work/foxterm-lcars-$VERSION-win64"
rm -rf "$stage"
mkdir -p "$stage"

cp /work/build-win32/bin/foxterm.exe "$stage/"
cp /work/build-win32/bin/libFOX-2.0.dll "$stage/"
cp -a /work/build-win32/bin/fonts "$stage/"
cp fox2/apps/foxterm/foxterm.png fox2/apps/foxterm/foxterm.ico "$stage/"
cp fox2/apps/foxterm/foxterm.1 "$stage/"
cp LICENSE "$stage/LICENSE.txt"
cp README.md "$stage/README.md"

echo "== runtime DLLs =="
packaging/foxterm-lcars/check-win32-dlls.sh \
  --copy-from "$sysroot/bin" \
  --copy-from /usr/x86_64-w64-mingw32/bin \
  "$stage"

echo "== strip executable and DLLs =="
strip=x86_64-w64-mingw32-strip
"$strip" --strip-all "$stage/foxterm.exe"
for dll in "$stage"/*.dll; do
  [ -f "$dll" ] || continue
  "$strip" --strip-unneeded "$dll"
done
ls -l "$stage"/*.exe "$stage"/*.dll

echo "== zip =="
mkdir -p /src/dist
zipfile="/src/dist/foxterm-lcars-$VERSION-win64.zip"
rm -f "$zipfile"
(cd /work && zip -qr "$zipfile" "foxterm-lcars-$VERSION-win64")

echo "== verify closure =="
verifydir=$(mktemp -d)
unzip -q "$zipfile" -d "$verifydir"
packaging/foxterm-lcars/check-win32-dlls.sh \
  "$verifydir/foxterm-lcars-$VERSION-win64"
rm -rf "$verifydir"

echo "== contents =="
unzip -l "$zipfile" | sed -n '4,25p'

echo "== done =="
ls -l "$zipfile"
