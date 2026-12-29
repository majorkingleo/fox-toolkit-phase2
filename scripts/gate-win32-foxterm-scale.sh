#!/usr/bin/env bash
#
# Win32 mixed-DPI scale check for FoxTerm.
#
# Builds the scalecheck harness (scripts/foxterm-scalecheck.cpp) against the
# existing CMake build in tmp/build-fox2-win-cmake and runs it on two attached
# monitors with different scale factors.  The harness drives the real
# TerminalWindow: it moves the LCARS window to the low-DPI monitor, then the
# high-DPI monitor, then back; checks native/Fox DPI, display scale, window
# size, terminal cell pitch, cell height, padding and grid columns/rows,
# tab strip height, LCARS header/footer/rail metrics and Antonio/title/label
# font sizes; and performs a real mouse click on the "+" button on each
# monitor.  It then detaches a tab into its own window and repeats the move on
# the detached window, checking that the source window keeps its metrics.  The
# normal skin gets a final low/high move for typography and padding.
#
# Run from MSYS2 MINGW64:
#   ./scripts/gate-win32-foxterm-scale.sh
#
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$ROOT/tmp/build-fox2-win-cmake"
RUN="$ROOT/tmp/foxterm-scale-check"
APP="$ROOT/fox2/apps/foxterm"

if [ ! -f "$BUILD/lib/libFOX-2.0.dll.a" ] || [ ! -f "$BUILD/bin/libFOX-2.0.dll" ]; then
  echo "error: Win32 CMake build not found in $BUILD; build it first:" >&2
  echo "  ./scripts/build-fox2-mingw.sh --cmake" >&2
  exit 2
  fi
if ! command -v g++ >/dev/null 2>&1; then
  echo "error: g++ not found; run this script in the MSYS2 MINGW64 environment" >&2
  exit 2
  fi

mkdir -p "$RUN/appdata"
g++ -std=c++17 -g -O0 -DWIN32 \
  -DHAVE_BZ2LIB_H=1 -DHAVE_JPEG_H=1 -DHAVE_JXL_H=1 -DHAVE_LZMA_H=1 \
  -DHAVE_TIFF_H=1 -DHAVE_ZLIB_H=1 -DNO_XIM \
  -DFOXTERM_VERSION_STRING='"scalecheck"' \
  -I"$ROOT/fox2/include" -I"$BUILD/include" -I"$APP" \
  "$ROOT/scripts/foxterm-scalecheck.cpp" \
  "$APP/HistoryDialog.cpp" \
  "$APP/HistoryView.cpp" \
  "$APP/LcarsButton.cpp" \
  "$APP/LcarsFrame.cpp" \
  "$APP/LcarsPalette.cpp" \
  "$APP/Profiles.cpp" \
  "$APP/RailShells.cpp" \
  "$APP/RailShells_win32.cpp" \
  "$APP/TerminalTabBar.cpp" \
  "$APP/TerminalWindow.cpp" \
  "$APP/desktopicon.cpp" \
  -o "$RUN/scalecheck.exe" \
  -L"$BUILD/lib" -lFOX-2.0 \
  -lm -lcomctl32 -lwsock32 -lwinspool -lmpr -lgdi32 -limm32 -lmsimg32 \
  -lgdiplus -lkernel32 -luser32 -lshell32 -lole32 -loleaut32 -luuid \
  -lcomdlg32 -ladvapi32

export PATH="$BUILD/bin:/mingw64/bin:$PATH"
export FOXTERM_FONT_DIR="$(cygpath -w "$APP/fonts")"
export FOXTERM_SCALE_APPDATA="$(cygpath -w "$RUN/appdata")"
"$RUN/scalecheck.exe"
