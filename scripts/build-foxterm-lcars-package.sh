#!/usr/bin/env bash
#
# Build the FOXTerm LCARS release artifacts in the distribution container that
# matches them.
#
#   ./scripts/build-foxterm-lcars-package.sh --target appimage   # .AppImage
#   ./scripts/build-foxterm-lcars-package.sh --target win64      # Windows .zip
#   ./scripts/build-foxterm-lcars-package.sh --target all
#
# Options:
#   --target NAME    appimage, win64 or all (default: all)
#   --engine NAME    docker or podman (default: whichever is installed)
#   --no-cache       build the image without the layer cache
#   --rebuild-image  rebuild the image even if it exists
#   -h, --help       show this help
#
# Environment:
#   ENGINE   same as --engine
#   VERSION  override the artifact version
#
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
DIST="$ROOT/dist"
PACKAGING="$ROOT/packaging/foxterm-lcars"

targets=all
engine=${ENGINE:-}
no_cache=no
rebuild_image=no

while [ $# -gt 0 ]; do
  case "$1" in
    --target)
      [ $# -gt 1 ] || { echo "error: --target needs a name" >&2; exit 2; }
      targets=$2; shift ;;
    --engine)
      [ $# -gt 1 ] || { echo "error: --engine needs a name" >&2; exit 2; }
      engine=$2; shift ;;
    --no-cache) no_cache=yes ;;
    --rebuild-image) rebuild_image=yes ;;
    -h|--help) sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "error: unknown option '$1'" >&2; exit 2 ;;
  esac
  shift
done

case "$targets" in
  appimage|win64) target_list=("$targets") ;;
  all) target_list=(appimage win64) ;;
  *) echo "error: --target must be appimage, win64 or all" >&2; exit 2 ;;
esac

if [ -z "$engine" ]; then
  for candidate in docker podman; do
    command -v "$candidate" >/dev/null 2>&1 && { engine=$candidate; break; }
  done
fi
[ -n "$engine" ] || { echo "error: neither docker nor podman found" >&2; exit 1; }
command -v "$engine" >/dev/null 2>&1 ||
  { echo "error: $engine is not on PATH" >&2; exit 1; }

VERSION=${VERSION:-$("$ROOT/scripts/foxterm-version.sh")}
echo "== FOXTerm LCARS $VERSION ====================================="
echo "   engine : $engine"
echo "   targets: ${target_list[*]}"
mkdir -p "$DIST"

image_name() { printf 'foxterm-lcars-build-%s:latest' "$1"; }
dockerfile_for() {
  case "$1" in
    appimage) echo "$PACKAGING/appimage.Dockerfile" ;;
    win64) echo "$PACKAGING/fedora-win64.Dockerfile" ;;
  esac
}

build_image() {
  local name=$1 image dockerfile
  image=$(image_name "$name")
  dockerfile=$(dockerfile_for "$name")
  if [ "$rebuild_image" = no ] && [ "$no_cache" = no ] &&
     "$engine" image inspect "$image" >/dev/null 2>&1; then
    echo "==> reusing image $image"
    return
  fi
  echo "==> building image $image from $(basename "$dockerfile")"
  local args=(build -t "$image" -f "$dockerfile")
  [ "$no_cache" = yes ] && args+=(--no-cache)
  "$engine" "${args[@]}" "$PACKAGING"
}

for target in "${target_list[@]}"; do
  echo
  build_image "$target"
  echo "==> $target"
  "$engine" run --rm \
    -v "$ROOT:/src" -w /src \
    -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" -e VERSION="$VERSION" \
    "$(image_name "$target")" /bin/sh \
    "/src/packaging/foxterm-lcars/build-$target.sh"

  if [ "$target" = appimage ]; then
    echo "==> verifying appimage in ubuntu:24.04"
    "$engine" run --rm \
      -v "$ROOT:/src:ro" -v "$DIST:/pkg:ro" \
      ubuntu:24.04 /bin/sh "/src/packaging/foxterm-lcars/verify-appimage.sh"
  fi
done

echo
echo "== artifacts =="
ls -l "$DIST"/*.AppImage "$DIST"/*.zip 2>/dev/null || true
