#!/usr/bin/env bash
#
# FoxTerm gate: the theme switcher of the hamburger menu.
#
# The menu offers the six built-in theme presets as radio entries, the same way
# chartdemo does: the check follows the colors in use, choosing an entry applies
# the theme to every window and writes [SETTINGS] theme, and FXApp::init applies
# that name again on the next start.  This gate drives the menu with the pointer
# and measures the committed frames:
#
#   1. a fresh registry starts in the classic theme: the tab strip is light and
#      the registry has no theme name;
#   2. FOX Breeze Dark from the menu repaints the strip dark, the status line
#      reports the choice, and the application stays up;
#   3. quitting writes theme=breeze-dark to the registry;
#   4. a restart with that registry comes up dark again;
#   5. a second registry picks FOX dark and saves theme=dark, so two entries and
#      the two write paths are covered.  Every switch starts from the classic
#      theme because the entry offsets of the menu are the classic ones: the
#      dark presets give menu rows another height.
#
# A theme change releases the theme role fonts, so a widget that cached one must
# still be recognized when the theme is applied to it; the terminal reads its
# font metrics right there and crashed before FXApp::retargetRoleFont() knew the
# released pointers.
#
#   ./scripts/gate-wayland-foxterm-theme.sh
#   ./scripts/gate-wayland-foxterm-theme.sh --bin=FILE --build=DIR
#
# Exit status is 0 when all phases pass, 1 when one fails, 2 when the harness
# could not start.
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-theme
OUT=tmp/wlxinject
SRC=tools/wlxinject.c
XML=scripts/protocols/wlr-virtual-pointer-unstable-v1.xml

MENUBUTTON=1000,13        # the hamburger button at the right end of the strip
STRIP=400,10              # a pixel of the tab strip, clear of tabs and buttons
BOTTOM=5,630              # a pixel of the status line when it is up
THEME_ENTRY=178           # offset of the Theme cascade in the menu
DARK=1                    # menu index of FOX dark
BREEZE_DARK=3             # menu index of FOX Breeze Dark

usage(){
  sed -n '2,29p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
  }

while [ $# -gt 0 ]; do
  case "$1" in
    --bin)     shift; BIN=$1 ;;
    --bin=*)   BIN=${1#*=} ;;
    --build)   shift; BUILD=$1 ;;
    --build=*) BUILD=${1#*=} ;;
    --run-dir) shift; RUN=$1 ;;
    --run-dir=*) RUN=${1#*=} ;;
    -h|--help) usage; exit 0 ;;
    *) echo "error: unknown option '$1'" >&2; usage >&2; exit 2 ;;
    esac
  shift
  done

[ -n "$BIN" ] || BIN="$BUILD/bin/foxterm"
if [ ! -x "$BIN" ]; then
  echo "error: no binary at $BIN (build with scripts/build-fox2-wayland.sh)" >&2
  exit 2
  fi
for tool in sway swaymsg wtype grim wayland-scanner cc python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 2; }
  done
if ! python3 -c 'import PIL' >/dev/null 2>&1; then
  echo "error: python3 with Pillow is needed to measure the frames" >&2
  exit 2
  fi

mkdir -p -- "$OUT"
wayland-scanner private-code "$XML" "$OUT/vptr-protocol.c" || exit 2
wayland-scanner client-header "$XML" "$OUT/wlr-virtual-pointer-unstable-v1-client-protocol.h" || exit 2
cc -O1 -Wall -I"$OUT" -o "$OUT/wlxinject" "$SRC" "$OUT/vptr-protocol.c" -lwayland-client || exit 2

rm -rf -- "$RUN"
mkdir -p -- "$RUN/dump"
RUN=$(cd -- "$RUN" && pwd)
chmod 700 "$RUN"
printf '%s\n' \
  'output HEADLESS-1 resolution 1024x640 bg #101010 solid_color' \
  'default_border pixel 0' >"$RUN/config"

export XDG_RUNTIME_DIR="$RUN"
export HOME="$RUN/home"
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS DBUS_SYSTEM_BUS_ADDRESS XDG_CONFIG_HOME SWAYSOCK
export WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman WLR_HEADLESS_OUTPUTS=1
export WLXINJECT_WIDTH=1024 WLXINJECT_HEIGHT=640
mkdir -p "$HOME/.config"

sway --unsupported-gpu -c "$RUN/config" >"$RUN/sway.log" 2>&1 &
sway_pid=$!
app_pid=
cleanup(){
  [ -n "$app_pid" ] && kill "$app_pid" 2>/dev/null
  kill "$sway_pid" 2>/dev/null
  wait "$sway_pid" 2>/dev/null
  }
trap cleanup EXIT INT TERM

sock=""
for i in $(seq 1 200); do
  sock=$(ls "$RUN"/wayland-* 2>/dev/null | head -1)
  [ -n "$sock" ] && [ -S "$sock" ] && break
  sleep 0.05
  done
[ -n "$sock" ] || { echo "error: no sway socket" >&2; exit 2; }
export WAYLAND_DISPLAY=$(basename "$sock")
export SWAYSOCK=$(ls "$RUN"/sway-ipc.*.sock 2>/dev/null | head -1)

fail=0
note(){
  echo "FAIL: $*" >&2
  fail=1
  }

alive(){
  [ -n "$app_pid" ] && kill -0 "$app_pid" 2>/dev/null
  }

titles(){
  swaymsg -t get_tree 2>/dev/null | python3 -c "
import json,sys
try: t=json.load(sys.stdin)
except Exception: sys.exit(0)
def walk(n):
    if n.get('name'): print(n['name'])
    for c in n.get('nodes',[])+n.get('floating_nodes',[]): walk(c)
walk(t)"
  }

wait_title(){
  local pattern=$1 limit=${2:-80} i
  for i in $(seq 1 "$limit"); do
    titles | grep -q "$pattern" && return 0
    sleep 0.1
    done
  return 1
  }

click(){
  "$OUT/wlxinject" "${1%,*}" "${1#*,}" move sleep:120 down sleep:120 up sleep:250 >/dev/null 2>&1
  sleep 0.5
  }

marks(){
  wc -l <"$RUN/app.log" 2>/dev/null || echo 0
  }

# Position of the last popup the application created, from the trace
popup_pos(){
  grep "create popup" "$RUN/app.log" | tail -1 | sed -E 's/.*at \+([0-9]+)\+([0-9]+) [0-9]+x[0-9]+.*/\1 \2/'
  }

start_app(){
  rm -f "$RUN/app.log"
  FOX_WAYLAND_TRACE=1 FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" \
      --execute /bin/sh -c "printf 'theme\n'; sleep 300" >>"$RUN/app.log" 2>&1 &
  app_pid=$!
  if ! wait_title "FoxTerm - Terminal" 80; then
    note "no FoxTerm window appeared"
    return 1
    fi
  sleep 0.6
  swaymsg '[title="FoxTerm - Terminal"] focus' >/dev/null 2>&1
  sleep 0.4
  }

stop_app(){
  [ -n "$app_pid" ] || return 0
  kill "$app_pid" 2>/dev/null
  wait "$app_pid" 2>/dev/null
  app_pid=""
  }

# Choose an entry of the theme submenu of the hamburger menu
choose_theme(){
  local index=$1 before pos x y
  before=$(marks)
  click "$MENUBUTTON"
  pos=$(popup_pos)
  case "$pos" in *" "*) ;; *) note "the hamburger menu did not open"; return 1 ;; esac
  x=${pos% *}
  y=${pos#* }
  click "$((x+20)),$((y+THEME_ENTRY))"
  for i in $(seq 1 40); do
    [ "$(tail -n +"$before" "$RUN/app.log" | grep -c "create popup")" -ge 2 ] && break
    sleep 0.1
    done
  pos=$(popup_pos)
  case "$pos" in *" "*) ;; *) note "the theme submenu did not open"; return 1 ;; esac
  x=${pos% *}
  y=${pos#* }
  click "$((x+20)),$((y+13+23*index))"
  sleep 0.5
  }

# Sample one pixel of a committed frame as "r g b"
pixel(){
  python3 - "$1" "${2%,*}" "${2#*,}" <<'PY'
import sys
from PIL import Image
image=Image.open(sys.argv[1]).convert("RGB")
x,y=int(sys.argv[2]),int(sys.argv[3])
r,g,b=image.getpixel((x,y))
print("%d %d %d"%(r,g,b))
PY
  }

expect_strip(){
  local file=$1 want=$2 what=$3 r g b
  read -r r g b <<<"$(pixel "$file" "$STRIP" 2>/dev/null)"
  if [ "$want" = light ]; then
    if [ "${r:-0}" -lt 150 ]; then note "the tab strip is not light after $what ($r $g $b)"; return 1; fi
  else
    if [ "${r:-255}" -gt 100 ]; then note "the tab strip is not dark after $what ($r $g $b)"; return 1; fi
    fi
  echo "    the tab strip is $want after $what"
  }

# --- Phase 1: a fresh registry starts in the classic theme -------------------
echo "==> phase 1: the default theme"
start_app || exit 1
grim "$RUN/frame-classic.png" 2>>"$RUN/grim.log" || note "grim could not capture the first frame"
expect_strip "$RUN/frame-classic.png" light "a fresh start"
if grep -q "^theme=" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  note "a fresh registry already carries a theme name"
else
  echo "    the registry has no theme name yet"
  fi
if grep -q "create popup" "$RUN/app.log"; then
  note "a popup appeared without a click"
  fi

# --- Phase 2: FOX Breeze Dark from the menu ---------------------------------
echo "==> phase 2: FOX Breeze Dark from the menu"
choose_theme $BREEZE_DARK
if alive; then
  echo "    the application is still up"
else
  note "the application died on the theme switch"
  fi
grim "$RUN/frame-dark.png" 2>>"$RUN/grim.log" || note "grim could not capture the dark frame"
expect_strip "$RUN/frame-dark.png" dark "the switch to FOX Breeze Dark"
read -r r g b <<<"$(pixel "$RUN/frame-dark.png" "$BOTTOM" 2>/dev/null)"
if [ "$r" = 12 ] && [ "$g" = 12 ] && [ "$b" = 12 ]; then
  note "the status line did not report the theme change"
else
  echo "    the status line reports the change"
  fi

# --- Phase 3: the choice is written on quit ---------------------------------
echo "==> phase 3: the registry keeps the choice"
wtype -s 250 -M ctrl -k q -m ctrl
sleep 1.0
wtype -s 250 -k Return
for i in $(seq 1 100); do
  alive || break
  sleep 0.1
  done
if alive; then
  note "the application did not quit"
  fi
stop_app
if grep -q "^theme=breeze-dark$" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  echo "    the registry holds theme=breeze-dark"
else
  note "the registry does not hold theme=breeze-dark"
  fi

# --- Phase 4: a restart comes up in the saved theme -------------------------
echo "==> phase 4: the saved theme applies again"
start_app || exit 1
grim "$RUN/frame-restart.png" 2>>"$RUN/grim.log" || note "grim could not capture the restart frame"
expect_strip "$RUN/frame-restart.png" dark "a restart with theme=breeze-dark"
stop_app

# --- Phase 5: a second preset from a fresh registry -------------------------
# The entry offsets below are those of the classic theme, so each switch starts
# from a window in the classic theme; the dark presets measure their rows
# differently and would need their own geometry.
echo "==> phase 5: FOX dark from a fresh registry"
export HOME="$RUN/home-dark"
mkdir -p "$HOME/.config"
start_app || exit 1
choose_theme $DARK
grim "$RUN/frame-foxdark.png" 2>>"$RUN/grim.log" || note "grim could not capture the second frame"
expect_strip "$RUN/frame-foxdark.png" dark "the switch to FOX dark"
wtype -s 250 -M ctrl -k q -m ctrl
sleep 1.0
wtype -s 250 -k Return
for i in $(seq 1 100); do
  alive || break
  sleep 0.1
  done
stop_app
if grep -q "^theme=dark$" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  echo "    the registry holds theme=dark"
else
  note "the registry does not hold theme=dark"
  fi

if [ "$fail" -ne 0 ]; then
  echo "FAIL: see $RUN/app.log" >&2
  exit 1
  fi
echo "PASS: the theme menu switches, reports, remembers and restores the theme"
exit 0
