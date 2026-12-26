#!/bin/sh
# Check the AppImage in a clean, newer container: no missing libraries, the
# launcher can select both backends, fonts and desktop metadata are present.
# The package is mounted read-only at /pkg.
set -eu

image=$(ls /pkg/*.AppImage | head -1)
echo "== checking $(basename "$image") =="

fail=0
ok() { printf '   ok   %s\n' "$*"; }
bad() { printf '   FAIL %s\n' "$*"; fail=$((fail + 1)); }

echo "== runtime libraries =="
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y --no-install-recommends \
  libwayland-client0 libxkbcommon0 libfontconfig1 libfreetype6 \
  libjpeg-turbo8 libx11-6 libxext6 libxft2 libxrender1 libxrandr2 \
  libxcursor1 libxfixes3 libxi6 zlib1g libbz2-1.0 liblzma5 \
  desktop-file-utils >/tmp/deps.log 2>&1 || {
    echo "error: could not install the runtime libraries"; tail -10 /tmp/deps.log; exit 1
  }

work=$(mktemp -d)
cd "$work"

if FOXTERM_PLATFORM=x11 "$image" --appimage-extract-and-run --version >/tmp/version 2>&1; then
  grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' /tmp/version &&
    ok "--appimage-extract-and-run works without FUSE" ||
    bad "unexpected version output: $(head -2 /tmp/version)"
else
  bad "the AppImage did not start: $(head -2 /tmp/version)"
fi

"$image" --appimage-extract >/dev/null
root="$work/squashfs-root"

[ -x "$root/AppRun" ] && ok "AppRun present" || bad "no AppRun"
[ -x "$root/usr/bin/foxterm-lcars" ] && ok "launcher present" || bad "no launcher"
for variant in wayland x11; do
  binary="$root/usr/lib/foxterm-lcars/$variant/foxterm"
  if [ -x "$binary" ] && [ -e "$root/usr/lib/foxterm-lcars/$variant/libFOX-2.0.so.0" ]; then
    ok "$variant variant with FOX library"
    missing=$(ldd "$binary" | grep 'not found' || true)
    [ -z "$missing" ] && ok "$variant resolves" || bad "$variant unresolved: $missing"
  else
    bad "$variant variant missing"
  fi
done

for variant in wayland x11; do
  if FOXTERM_PLATFORM="$variant" "$root/AppRun" --version >/tmp/version 2>&1; then
    ok "$variant launcher runs"
  else
    bad "$variant launcher failed: $(head -2 /tmp/version)"
  fi
done

[ -f "$root/usr/share/foxterm/fonts/Antonio/Antonio[wght].ttf" ] &&
  ok "bundled fonts present" || bad "bundled fonts missing"
[ -f "$root/foxterm-lcars.desktop" ] && ok "desktop file at top level" ||
  bad "no desktop file"
[ -f "$root/.DirIcon" ] && ok ".DirIcon present" || bad "no .DirIcon"
if command -v desktop-file-validate >/dev/null 2>&1; then
  desktop-file-validate "$root/foxterm-lcars.desktop" &&
    ok "desktop file valid" || bad "desktop file invalid"
fi

echo
if [ "$fail" -eq 0 ]; then
  echo "== appimage PASS =="
  exit 0
fi
echo "== appimage FAIL: $fail check(s) =="
exit 1
