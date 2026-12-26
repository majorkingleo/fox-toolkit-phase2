#!/bin/sh
# Launcher for the packaged FOXTerm LCARS application.  It picks the Wayland or
# X11 build of the library, both of which are installed beside it, and points
# FOXTerm at the bundled fonts.  FOXTERM_PLATFORM=wayland|x11 overrides the
# automatic choice.
set -eu

self=$0
if command -v readlink >/dev/null 2>&1; then
  resolved=$(readlink -f "$0" 2>/dev/null || true)
  [ -n "$resolved" ] && self=$resolved
fi
prefix=$(cd "$(dirname "$self")/.." && pwd)
libdir="$prefix/lib/foxterm-lcars"
fontdir="$prefix/share/foxterm/fonts"

platform=${FOXTERM_PLATFORM:-}
case "$platform" in
  wayland|x11) ;;
  *) platform= ;;
esac

if [ -z "$platform" ]; then
  if [ -n "${WAYLAND_DISPLAY:-}" ]; then
    case "$WAYLAND_DISPLAY" in
      /*) sock=$WAYLAND_DISPLAY ;;
      *)  sock=${XDG_RUNTIME_DIR:-}/$WAYLAND_DISPLAY ;;
    esac
    [ -S "$sock" ] && platform=wayland
  fi
  if [ -z "$platform" ] && [ -n "${DISPLAY:-}" ]; then
    platform=x11
  fi
fi

if [ -z "$platform" ]; then
  echo "foxterm-lcars: no windowing session (set WAYLAND_DISPLAY or DISPLAY)" >&2
  exit 1
fi

if [ ! -x "$libdir/$platform/foxterm" ]; then
  if [ "$platform" = wayland ] && [ -x "$libdir/x11/foxterm" ]; then
    echo "foxterm-lcars: Wayland build missing, using X11" >&2
    platform=x11
  elif [ "$platform" = x11 ] && [ -x "$libdir/wayland/foxterm" ]; then
    echo "foxterm-lcars: X11 build missing, using Wayland" >&2
    platform=wayland
  else
    echo "foxterm-lcars: no $platform build in $libdir" >&2
    exit 1
  fi
fi

export FOXTERM_FONT_DIR="$fontdir"
libpath=${LD_LIBRARY_PATH:-}
case ":$libpath:" in
  *":$libdir/$platform:"*) ;;
  *) export LD_LIBRARY_PATH="$libdir/$platform${libpath:+:$libpath}" ;;
esac
exec "$libdir/$platform/foxterm" "$@"
