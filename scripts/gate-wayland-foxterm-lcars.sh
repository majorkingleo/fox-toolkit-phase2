#!/usr/bin/env bash
#
# FoxTerm gate: the LCARS skin on Wayland.
#
# The skin is app-only; in LCARS mode the top-level requests client-side
# decorations so the compositor draws no title bar, and LcarsFrame paints the
# header, rails, footer, cutout, tab strip and window controls itself.  This
# gate checks the live switch normal -> LCARS -> normal, the saved setting,
# a restart in LCARS mode, and that the child PTY stays alive across switches.
#
#   ./scripts/gate-wayland-foxterm-lcars.sh
#   ./scripts/gate-wayland-foxterm-lcars.sh --bin=FILE --build=DIR
#
# Exit status is 0 when the skin checks pass, 1 when one fails, 2 when the
# harness could not start.
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-lcars
OUT=tmp/wlxinject
SRC=tools/wlxinject.c
XML=scripts/protocols/wlr-virtual-pointer-unstable-v1.xml

usage(){
  sed -n '2,18p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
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
for tool in sway swaymsg grim wayland-scanner cc python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 2; }
  done
if ! python3 -c 'import PIL' >/dev/null 2>&1; then
  echo "error: python3 with Pillow is needed to measure the frame" >&2
  exit 2
  fi

mkdir -p -- "$OUT"
wayland-scanner private-code "$XML" "$OUT/vptr-protocol.c" || exit 2
wayland-scanner client-header "$XML" "$OUT/wlr-virtual-pointer-unstable-v1-client-protocol.h" || exit 2
cc -O1 -Wall -I"$OUT" -o "$OUT/wlxinject" "$SRC" "$OUT/vptr-protocol.c" -lwayland-client || exit 2

rm -rf -- "$RUN"
mkdir -p -- "$RUN/dump" "$RUN/home/.config"
RUN=$(cd -- "$RUN" && pwd)
chmod 700 "$RUN"
printf '%s\n' \
  'output HEADLESS-1 resolution 1024x640 bg #203040 solid_color' \
  'default_border pixel 0' >"$RUN/config"

export XDG_RUNTIME_DIR="$RUN"
export HOME="$RUN/home"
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

click(){
  "$OUT/wlxinject" "${1%,*}" "${1#*,}" move sleep:120 down sleep:120 up sleep:250 >/dev/null 2>&1
  sleep 0.45
  }

window_info(){
  swaymsg -t get_tree 2>/dev/null | python3 -c "
import json,sys
try: t=json.load(sys.stdin)
except Exception: sys.exit(1)
found=False
def walk(n):
    global found
    if n.get('name')=='FoxTerm - Terminal':
        r=n['rect']; d=n.get('deco_rect') or {}
        print(r['x'],r['y'],r['width'],r['height'],d.get('height',0)); found=True
    for c in n.get('nodes',[])+n.get('floating_nodes',[]): walk(c)
walk(t)
"
  }

wait_window(){
  local i info
  for i in $(seq 1 100); do
    info=$(window_info)
    if [ -n "$info" ]; then
      echo "$info"
      return 0
      fi
    sleep 0.1
    done
  return 1
  }

popup_count(){
  awk '/create popup/{n++} END{print n+0}' "$RUN/app.log" 2>/dev/null || echo 0
  }

popup_pos(){
  grep "create popup" "$RUN/app.log" | tail -1 | sed -E 's/.*at \+([0-9]+)\+([0-9]+) [0-9]+x[0-9]+.*/\1 \2/'
  }

wait_popup(){
  local want=$1 i pos
  for i in $(seq 1 60); do
    [ "$(popup_count)" -ge "$want" ] && break
    sleep 0.1
    done
  [ "$(popup_count)" -ge "$want" ] || return 1
  pos=$(popup_pos)
  case "$pos" in *" "*) echo "$pos"; return 0 ;; *) return 1 ;; esac
  }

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

start_app(){
  rm -f "$RUN/app.log" "$RUN/child.pid"
  FOX_WAYLAND_TRACE=1 FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" "$@" \
      --execute /bin/sh -c "echo \$\$ > $RUN/child.pid; printf 'LCARS gate\n'; sleep 300" >>"$RUN/app.log" 2>&1 &
  app_pid=$!
  INFO=$(wait_window) || { note "no FoxTerm window appeared"; return 1; }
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

child_alive(){
  local pid
  pid=$(cat "$RUN/child.pid" 2>/dev/null || true)
  [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null
  }

# Switch through the Skin cascade.  The normal menu uses 23 px rows, the LCARS
# theme 26 px rows; both popup positions are reported relative to the shell.
choose_skin(){
  local lcars=$1 from=$2 wx=$3 wy=$4 ww=$5 wh=$6
  local before px py sx sy cascade item=0
  before=$(popup_count)
  if [ "$from" = lcars ]; then
    click "$((wx+ww-72)),$((wy+50))"
    read -r px py <<<"$(wait_popup "$((before+1))")" || { note "the hamburger menu did not open"; return 1; }
    cascade=$((py+256))
    click "$((wx+px+20)),$((wy+cascade))"
    read -r sx sy <<<"$(wait_popup "$((before+2))")" || { note "the Skin submenu did not open"; return 1; }
    item=$((23 + 26*lcars))
    else
    click "$((wx+ww-24)),$((wy+13))"
    read -r px py <<<"$(wait_popup "$((before+1))")" || { note "the hamburger menu did not open"; return 1; }
    cascade=$((py+224))
    click "$((wx+px+20)),$((wy+cascade))"
    read -r sx sy <<<"$(wait_popup "$((before+2))")" || { note "the Skin submenu did not open"; return 1; }
    item=$((13 + 23*lcars))
    fi
  click "$((wx+sx+25)),$((wy+sy+item))"
  }

wait_skin(){
  local want=$1 i info deco
  for i in $(seq 1 60); do
    info=$(window_info)
    if [ -n "$info" ]; then
      deco=$(echo "$info" | awk '{print $5}')
      if [ "$want" = lcars ] && [ "$deco" = 0 ]; then echo "$info"; return 0; fi
      if [ "$want" = normal ]; then echo "$info"; return 0; fi
      fi
    sleep 0.1
    done
  return 1
  }

# --- Phase 1: live switch normal -> LCARS -----------------------------------
echo "==> phase 1: switch to LCARS from the normal window"
start_app || exit 1
read -r wx wy ww wh deco <<<"$INFO"
child=$(cat "$RUN/child.pid")
choose_skin 1 normal "$wx" "$wy" "$ww" "$wh"
INFO=$(wait_skin lcars) || note "the LCARS skin did not become client-decorated"
read -r wx wy ww wh deco <<<"$INFO"
sleep 0.5
if alive && kill -0 "$child" 2>/dev/null; then
  echo "    the window survived the switch and its child is still running"
else
  note "the child did not survive the skin switch"
  fi
if grep -q "skin=lcars" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  echo "    the registry records skin=lcars"
else
  note "the registry did not record skin=lcars"
  fi
grim "$RUN/lcars.png" 2>>"$RUN/grim.log" || note "grim could not capture LCARS"
read -r r g b <<<"$(pixel "$RUN/lcars.png" "$((wx+300)),$((wy+5))" 2>/dev/null)"
if [ "$r" = 0 ] && [ "$g" = 0 ] && [ "$b" = 0 ]; then
  echo "    the LCARS header text field is black"
else
  note "the LCARS header text field is not black ($r $g $b)"
  fi
read -r r g b <<<"$(pixel "$RUN/lcars.png" "$((wx+15)),$((wy+10))" 2>/dev/null)"
if [ "$r" = 255 ] && [ "$g" = 214 ] && [ "$b" = 112 ]; then
  echo "    the LCARS header cap is gold"
else
  note "the LCARS header cap is not gold ($r $g $b)"
  fi
read -r r g b <<<"$(pixel "$RUN/lcars.png" "$((wx+300)),$((wy+200))" 2>/dev/null)"
if [ "$r" = 0 ] && [ "$g" = 0 ] && [ "$b" = 0 ]; then
  echo "    the terminal cutout is black"
else
  note "the terminal cutout is not black ($r $g $b)"
  fi

# --- Phase 2: live switch LCARS -> normal -----------------------------------
echo "==> phase 2: switch back to normal"
choose_skin 0 lcars "$wx" "$wy" "$ww" "$wh"
sleep 0.5
INFO=$(window_info)
read -r wx wy ww wh deco <<<"$INFO"
if alive && kill -0 "$child" 2>/dev/null; then
  echo "    the child survived the switch back"
else
  note "the child did not survive the switch back"
  fi
if grep -q "skin=normal" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  echo "    the registry records skin=normal"
else
  note "the registry did not record skin=normal"
  fi
grim "$RUN/normal.png" 2>>"$RUN/grim.log" || note "grim could not capture normal"
read -r r g b <<<"$(pixel "$RUN/normal.png" "$((wx+300)),$((wy+10))" 2>/dev/null)"
if [ "${r:-0}" -gt 200 ] && [ "${g:-0}" -gt 200 ] && [ "${b:-0}" -gt 200 ]; then
  echo "    the normal tab strip is back"
else
  note "the normal tab strip did not come back ($r $g $b)"
  fi

# --- Phase 3: choose LCARS again, quit, restart from the saved setting -----
echo "==> phase 3: save LCARS and restore it on restart"
choose_skin 1 normal "$wx" "$wy" "$ww" "$wh"
INFO=$(wait_skin lcars) || note "the second switch to LCARS failed"
sleep 0.4
stop_app
if grep -q "skin=lcars" "$HOME/.config/FoxTerm.rc" 2>/dev/null; then
  echo "    the registry still holds skin=lcars"
else
  note "the registry lost skin=lcars on quit"
  fi
start_app || exit 1
read -r wx wy ww wh deco <<<"$INFO"
if [ "$deco" = 0 ]; then
  echo "    a restart with the saved setting is borderless"
else
  note "a restart with skin=lcars still got a compositor title bar"
  fi
sleep 0.5
grim "$RUN/restart.png" 2>>"$RUN/grim.log" || note "grim could not capture the restart"
read -r r g b <<<"$(pixel "$RUN/restart.png" "$((wx+300)),$((wy+5))" 2>/dev/null)"
if [ "$r" = 0 ] && [ "$g" = 0 ] && [ "$b" = 0 ]; then
  echo "    the restart paints the LCARS header"
else
  note "the restart did not paint the LCARS header ($r $g $b)"
  fi
stop_app
if grep -q "decoration of window .* is client side" "$RUN/app.log"; then
  echo "    the compositor was asked for client-side decorations"
else
  note "the LCARS window never requested client-side decorations"
  fi

if [ "$fail" -ne 0 ]; then
  echo "FAIL: see $RUN/app.log" >&2
  exit 1
  fi
echo "PASS: the Wayland LCARS skin switches live, persists and draws its own title bar"
exit 0
