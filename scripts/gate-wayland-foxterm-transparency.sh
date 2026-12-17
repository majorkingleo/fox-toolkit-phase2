#!/usr/bin/env bash
#
# FoxTerm gate: background-only transparency on the Wayland backend.
#
# The terminal can make only its cell backgrounds translucent while text,
# cursor, selection foregrounds and all chrome stay opaque.  This gate checks
# the committed frames with FOX_WAYLAND_DUMP_ALPHA:
#
#   1. background mode at 50%: the cell background has alpha about 128, the tab
#      strip stays 255, and glyph pixels include opaque and antialiased alpha;
#   2. background mode at 0%: the cell background has alpha 0 and the glyphs
#      stay opaque, so only the text is visible over the desktop;
#   3. window mode at 50%: the whole surface, including the tab strip, has
#      alpha about 128;
#   4. the Transparency and Background opacity menus switch both live on an
#      open window, including 0% background, without restarting the child.
#
#   ./scripts/gate-wayland-foxterm-transparency.sh
#   ./scripts/gate-wayland-foxterm-transparency.sh --bin=FILE --build=DIR
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-transparency
OUT=tmp/wlxinject
SRC=tools/wlxinject.c
XML=scripts/protocols/wlr-virtual-pointer-unstable-v1.xml
MENUBUTTON=1000,13
TRANSPARENCY_ENTRY=155
BGOPACITY_ENTRY=178

usage(){
  sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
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
for tool in sway swaymsg wtype wayland-scanner cc python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 2; }
  done

mkdir -p -- "$OUT"
wayland-scanner private-code "$XML" "$OUT/vptr-protocol.c" || exit 2
wayland-scanner client-header "$XML" "$OUT/wlr-virtual-pointer-unstable-v1-client-protocol.h" || exit 2
cc -O1 -Wall -I"$OUT" -o "$OUT/wlxinject" "$SRC" "$OUT/vptr-protocol.c" -lwayland-client || exit 2

rm -rf -- "$RUN"
mkdir -p -- "$RUN/dump"
RUN=$(cd -- "$RUN" && pwd)
chmod 700 "$RUN"
printf '%s\n' \
  'output HEADLESS-1 resolution 1024x640 bg #102030 solid_color' \
  'default_border pixel 0' >"$RUN/config"

export XDG_RUNTIME_DIR="$RUN"
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS DBUS_SYSTEM_BUS_ADDRESS XDG_CONFIG_HOME SWAYSOCK
export WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman WLR_HEADLESS_OUTPUTS=1
export WLXINJECT_WIDTH=1024 WLXINJECT_HEIGHT=640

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

seed_home(){
  local home=$1 mode=$2 opacity=$3
  mkdir -p "$home/.config"
  cat >"$home/.config/FoxTerm.rc" <<INI
[SETTINGS]
activeProfile=default

[APPEARANCE]
transparencyMode=$mode
backgroundOpacity=$opacity

[PROFILE.default]
name=Default
shell=/bin/sh
term=xterm-256color
kind=1
scrollback=10000
cursor=0
closeonexit=false
confirm=false
INI
  }

start_app(){
  local home=$1
  export HOME="$home"
  rm -f "$RUN"/dump/*.pam
  FOX_WAYLAND_TRACE=1 FOX_WAYLAND_DUMP="$RUN/dump" FOX_WAYLAND_DUMP_ALPHA=1 \
  FOX_WAYLAND_DUMP_FRAMES=1 "$BIN" --execute /bin/sh -c '
i=0
while [ $i -lt 300 ]; do
printf "TRANSPARENCY %03d ABCDEFGHIJKLMNOPQRSTUVWXYZ\n" $i
i=$((i+1))
sleep 0.2
done
sleep 60' >>"$RUN/app.log" 2>&1 &
  app_pid=$!
  for i in $(seq 1 100); do
    [ -f "$RUN/app.log" ] && grep -q "create window parent 1" "$RUN/app.log" && break
    sleep 0.05
    done
  sleep 0.8
  }

stop_app(){
  [ -n "$app_pid" ] || return 0
  kill "$app_pid" 2>/dev/null
  wait "$app_pid" 2>/dev/null
  app_pid=""
  }

latest_frame(){
  ls -t "$RUN"/dump/window-2-*.pam 2>/dev/null | head -1
  }

wait_new_frame(){
  local old=$1 i cur
  for i in $(seq 1 100); do
    cur=$(latest_frame)
    [ -n "$cur" ] && [ "$cur" != "$old" ] && { echo "$cur"; return 0; }
    sleep 0.05
    done
  return 1
  }

click(){
  "$OUT/wlxinject" "${1%,*}" "${1#*,}" move sleep:120 down sleep:120 up sleep:250 >/dev/null 2>&1
  sleep 0.35
  }

popup_pos(){
  grep "create popup" "$RUN/app.log" | tail -1 | sed -E 's/.*at \+([0-9]+)\+([0-9]+) [0-9]+x[0-9]+.*/\1 \2/'
  }

# Print: grid_background_alpha strip_alpha glyph_opaque glyph_edge
measure_frame(){
  python3 - "$1" <<'PY'
import sys
path=sys.argv[1]
parts=open(path,'rb').read().split(b'\n',5)
w,h=map(int,parts[1].split())
raw=parts[5]
def alpha(x,y):
    return raw[(y*w+x)*4+3]
bg=alpha(2,h//3)
strip=alpha(w//2,10)
opaque=0
edge=0
for y in range(36,h-20):
    for x in range(8,w-40):
        a=raw[(y*w+x)*4+3]
        if a==255: opaque+=1
        elif a>0 and a!=bg: edge+=1
print(bg,strip,opaque,edge)
PY
  }

check_frame(){
  local file=$1 wantbg=$2 wantstrip=$3 wantglyph=$4 what=$5
  local bg strip opaque edge
  read -r bg strip opaque edge <<<"$(measure_frame "$file")"
  echo "    $what: grid=$bg strip=$strip glyph255=$opaque glyphAA=$edge"
  if [ "$wantbg" = mid ]; then
    [ "$bg" -ge 125 ] && [ "$bg" -le 131 ] || note "$what: grid background alpha is $bg, expected about 128"
  else
    [ "$bg" = "$wantbg" ] || note "$what: grid background alpha is $bg, expected $wantbg"
    fi
  if [ "$wantstrip" = mid ]; then
    [ "$strip" -ge 125 ] && [ "$strip" -le 131 ] || note "$what: strip alpha is $strip, expected about 128"
  else
    [ "$strip" = "$wantstrip" ] || note "$what: strip alpha is $strip, expected $wantstrip"
    fi
  if [ "$wantglyph" = opaque ]; then
    [ "$opaque" -gt 100 ] || note "$what: no opaque glyph pixels found ($opaque)"
    [ "$edge" -gt 20 ] || note "$what: no antialiased glyph pixels found ($edge)"
    fi
  }

# --- Phase 1: background mode, 50% ------------------------------------------
echo "==> phase 1: background mode at 50%"
seed_home "$RUN/home-bg50" 2 50
start_app "$RUN/home-bg50"
frame=$(wait_new_frame "")
[ -n "$frame" ] || { note "no PAM frame was dumped"; frame=$(latest_frame); }
check_frame "$frame" mid 255 opaque "background 50%"
stop_app

# --- Phase 2: background mode, 0% -------------------------------------------
echo "==> phase 2: background mode at 0%"
seed_home "$RUN/home-bg0" 2 0
start_app "$RUN/home-bg0"
frame=$(wait_new_frame "")
[ -n "$frame" ] || { note "no PAM frame was dumped"; frame=$(latest_frame); }
check_frame "$frame" 0 255 opaque "background 0%"
stop_app

# --- Phase 3: window mode, 50% ----------------------------------------------
echo "==> phase 3: window mode at 50%"
seed_home "$RUN/home-win50" 1 50
start_app "$RUN/home-win50"
frame=$(wait_new_frame "")
[ -n "$frame" ] || { note "no PAM frame was dumped"; frame=$(latest_frame); }
check_frame "$frame" mid mid none "window 50%"
stop_app

# --- Phase 4: live menu switch to background 50% then 0% --------------------
echo "==> phase 4: Transparency and Background opacity menus act live"
seed_home "$RUN/home-menu" 0 100
start_app "$RUN/home-menu"
frame=$(wait_new_frame "")
check_frame "$frame" 255 255 none "off"

# Choose Background opacity -> 50% from the hamburger menu
before=$(wc -l <"$RUN/app.log")
frame=$(latest_frame)
click "$MENUBUTTON"
pos=$(popup_pos)
case "$pos" in *" "*) ;; *) note "the hamburger menu did not open"; pos="" ;; esac
if [ -n "$pos" ]; then
  x=${pos% *}; y=${pos#* }
  click "$((x+20)),$((y+BGOPACITY_ENTRY))"
  for i in $(seq 1 40); do
    [ "$(tail -n +"$((before+1))" "$RUN/app.log" | grep -c "create popup")" -ge 2 ] && break
    sleep 0.05
    done
  pos=$(popup_pos)
  case "$pos" in *" "*) ;; *) note "the Background opacity submenu did not open"; pos="" ;; esac
  if [ -n "$pos" ]; then
    x=${pos% *}; y=${pos#* }
    click "$((x+20)),$((y+13+23*3))"
    wait_new_frame "$frame" >/dev/null
    frame=$(latest_frame)
    check_frame "$frame" 255 255 none "off, 50% chosen"
    fi
  fi

# Choose Transparency -> Background
before=$(wc -l <"$RUN/app.log")
frame=$(latest_frame)
click "$MENUBUTTON"
pos=$(popup_pos)
case "$pos" in *" "*) ;; *) note "the hamburger menu did not open for the mode"; pos="" ;; esac
if [ -n "$pos" ]; then
  x=${pos% *}; y=${pos#* }
  click "$((x+20)),$((y+TRANSPARENCY_ENTRY))"
  for i in $(seq 1 40); do
    [ "$(tail -n +"$((before+1))" "$RUN/app.log" | grep -c "create popup")" -ge 2 ] && break
    sleep 0.05
    done
  pos=$(popup_pos)
  case "$pos" in *" "*) ;; *) note "the Transparency submenu did not open"; pos="" ;; esac
  if [ -n "$pos" ]; then
    x=${pos% *}; y=${pos#* }
    click "$((x+20)),$((y+13+23*2))"
    wait_new_frame "$frame" >/dev/null
    frame=$(latest_frame)
    check_frame "$frame" mid 255 opaque "background 50% live"
    fi
  fi

# Background opacity -> 0% while in background mode
before=$(wc -l <"$RUN/app.log")
frame=$(latest_frame)
click "$MENUBUTTON"
pos=$(popup_pos)
case "$pos" in *" "*) ;; *) note "the hamburger menu did not open for 0%"; pos="" ;; esac
if [ -n "$pos" ]; then
  x=${pos% *}; y=${pos#* }
  click "$((x+20)),$((y+BGOPACITY_ENTRY))"
  for i in $(seq 1 40); do
    [ "$(tail -n +"$((before+1))" "$RUN/app.log" | grep -c "create popup")" -ge 2 ] && break
    sleep 0.05
    done
  pos=$(popup_pos)
  case "$pos" in *" "*) ;; *) note "the Background opacity submenu did not open for 0%"; pos="" ;; esac
  if [ -n "$pos" ]; then
    x=${pos% *}; y=${pos#* }
    click "$((x+20)),$((y+13+23*5))"
    wait_new_frame "$frame" >/dev/null
    frame=$(latest_frame)
    check_frame "$frame" 0 255 opaque "background 0% live"
    fi
  fi
alive || note "the application ended during the transparency checks"
stop_app

if [ "$fail" = 0 ]; then
  echo "PASS: background-only transparency and live mode switches work on Wayland"
  fi
exit "$fail"
