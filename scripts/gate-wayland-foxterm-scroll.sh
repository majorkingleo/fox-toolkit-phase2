#!/usr/bin/env bash
#
# FoxTerm gate: output that overflows the grid, and scrolling in it.
#
# A child that prints more rows than the grid holds used to leave the window
# blank as soon as the view was scrolled: onPaint() placed every row at
# `contentY + padding + (row - firstrow) * cellh`, which is one firstrow*cellh
# too high, so a scrolled view drew above the window.  The view also stopped
# following the output, because the content size and the position were only
# updated in layout(), which on Wayland runs on a configure event only.
#
# The gate uses two coloured blocks instead of OCR: the child prints 120 rows on
# a red background and then 120 on a green one, so a frame tells which part of
# the output is on screen.
#
#   1. after the output the grid shows the end of the green block: the view
#      follows the output and paints the rows it says it paints;
#   2. Shift+PageUp reaches the red block, so scrolling back shows older rows;
#   3. Shift+PageDown returns to the end: green again, no red;
#   4. while scrolled up, new output must not move the view;
#   5. typing while scrolled up returns to the input line at the end;
#   6. after returning to the end, new output is followed again;
#   7. lines printed after the output overflowed the grid land on the rows
#      under each other, at the bottom: a red, a blue and a yellow line, one
#      second apart, are a cell height apart and the yellow one is the last
#      row above the cursor.  Once the scroll bar showed, every layout resized
#      the screen wide and narrow again (and reflowed it, which also lost the
#      cursor row), so output printed afterwards ended up in the middle of the
#      grid.
#   8. a full-screen program (the alternate screen, the way vim opens it) starts
#      at the first row, and no row of the shell's screen is painted above it.
#
#   ./scripts/gate-wayland-foxterm-scroll.sh
#   ./scripts/gate-wayland-foxterm-scroll.sh --bin=FILE --build=DIR
#
# Exit status is 0 when all phases pass, 1 when one fails, 2 when the harness
# could not start.
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-scroll

usage(){
  sed -n '2,34p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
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
for tool in sway swaymsg wtype grim python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 2; }
  done
if ! python3 -c 'import PIL' >/dev/null 2>&1; then
  echo "error: python3 with Pillow is needed to measure the frames" >&2
  exit 2
  fi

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
mkdir -p "$HOME"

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

# Count strongly red and strongly green pixels of the grid, so a frame tells
# which block of the output is on screen
block_pixels(){
  python3 - "$1" <<'PY'
import sys
from PIL import Image
image=Image.open(sys.argv[1]).convert("RGB")
width,height=image.size
data=image.tobytes()
red=green=0
for i in range(0,len(data),3):
    r=data[i]; g=data[i+1]; b=data[i+2]
    if r>100 and g<70 and b<70: red+=1
    elif g>100 and r<70 and b<90: green+=1
print("%d %d"%(red,green))
PY
  }

expect_block(){
  local file=$1 want=$2 what=$3 red green
  read -r red green <<<"$(block_pixels "$file" 2>/dev/null)"
  case "$want" in
    green)
      if [ "${green:-0}" -lt 200 ]; then note "the end of the output is not on screen after $what (red $red, green $green)"; return 1; fi
      if [ "${red:-0}" -gt 20 ]; then note "rows of the start are still on screen after $what (red $red)"; return 1; fi
      echo "    the grid shows the end of the output after $what"
      ;;
    red)
      if [ "${red:-0}" -lt 200 ]; then note "scrollback shows no earlier rows after $what (red $red, green $green)"; return 1; fi
      echo "    the grid shows earlier rows after $what"
      ;;
    esac
  }

# Number of pixels of the grid that differ between two frames.  The scroll bar
# column is left out: its thumb moves by a pixel whenever a row is added, also
# in a view that did not move.  A few dozen pixels are tolerated: the cursor
# block can be half visible at the bottom edge, and what is left of it moves
# when a typed line grows.
frame_difference(){
  python3 - "$1" "$2" <<'PY'
import sys
from PIL import Image
a=Image.open(sys.argv[1]).convert("RGB")
b=Image.open(sys.argv[2]).convert("RGB")
w,h=a.size
box=(0,0,w-24,h)
a=a.crop(box).tobytes()
b=b.crop(box).tobytes()
print(sum(1 for i in range(0,len(a),3) if a[i:i+3]!=b[i:i+3]))
PY
  }

type_line(){
  wtype -s 120 "$1"
  sleep 0.2
  wtype -s 120 -k Return
  sleep 0.6
  }

echo "==> phase 1: output longer than the grid follows to its end"
# The child prints a red block, a green block, and one green line per line it
# reads, so new output can be triggered from the keyboard.  A file trigger
# prints a line without keyboard input, for the check that new output does not
# move a view that is scrolled up.
export FOXTERM_GATE_TRIGGER="$RUN/trigger"
"$BIN" --execute /bin/sh -c '
( while :; do
    if [ -f "$FOXTERM_GATE_TRIGGER" ]; then
      rm -f "$FOXTERM_GATE_TRIGGER"
      printf "\033[42mEXT\033[0m\n"
    fi
    sleep 0.1
  done ) &
n=0; while [ $n -lt 120 ]; do printf "\033[41mRED%03d\033[0m\n" $n; n=$((n+1)); done
n=0; while [ $n -lt 120 ]; do printf "\033[42mGRN%03d\033[0m\n" $n; n=$((n+1)); done
while read x; do printf "\033[42mMOR %s\033[0m\n" "$x"; done
' >"$RUN/app.log" 2>&1 &
app_pid=$!
if ! wait_title "FoxTerm - Terminal" 80; then
  echo "FAIL: no FoxTerm window appeared" >&2
  exit 1
  fi
sleep 1.2
swaymsg '[title="FoxTerm - Terminal"] focus' >/dev/null 2>&1
sleep 0.4
grim "$RUN/frame-end.png" 2>>"$RUN/grim.log" || note "grim could not capture the follow frame"
expect_block "$RUN/frame-end.png" green "the output arrived"
alive || note "the application ended with the output"

echo "==> phase 2: Shift+PageUp shows earlier rows"
# a page is about one screen of 34 rows and the green block is 120 rows, so it
# takes four pages to reach the red block
for i in 1 2 3 4; do
  wtype -s 250 -M shift -k Page_Up -m shift
  sleep 0.35
  done
sleep 0.5
grim "$RUN/frame-up.png" 2>>"$RUN/grim.log" || note "grim could not capture the scrolled frame"
expect_block "$RUN/frame-up.png" red "two pages up"
alive || note "the application ended while scrolling"

echo "==> phase 3: Shift+PageDown returns to the end"
for i in 1 2 3 4 5 6; do
  wtype -s 200 -M shift -k Page_Down -m shift
  sleep 0.3
  done
sleep 0.5
grim "$RUN/frame-down.png" 2>>"$RUN/grim.log" || note "grim could not capture the frame at the end"
expect_block "$RUN/frame-down.png" green "paging back to the end"

echo "==> phase 4: while scrolled up, new output does not move the view"
wtype -s 250 -M shift -k Page_Up -m shift
sleep 0.4
grim "$RUN/frame-held-a.png" 2>>"$RUN/grim.log" || note "grim could not capture the held frame"
touch "$FOXTERM_GATE_TRIGGER"
sleep 0.8
grim "$RUN/frame-held-b.png" 2>>"$RUN/grim.log" || note "grim could not capture the second held frame"
moved=$(frame_difference "$RUN/frame-held-a.png" "$RUN/frame-held-b.png" 2>/dev/null)
if [ "${moved:-99999}" -lt 40 ]; then
  echo "    the view stayed where the user left it ($moved pixels differ)"
else
  note "new output moved a view that was scrolled up ($moved pixels differ)"
  fi

echo "==> phase 5: typing while scrolled up returns to the input line"
for i in 1 2 3 4; do
  wtype -s 250 -M shift -k Page_Up -m shift
  sleep 0.3
  done
sleep 0.4
grim "$RUN/frame-typing-a.png" 2>>"$RUN/grim.log" || note "grim could not capture the scrolled frame before typing"
expect_block "$RUN/frame-typing-a.png" red "scrolling up"
type_line 'back-down'
grim "$RUN/frame-typing-b.png" 2>>"$RUN/grim.log" || note "grim could not capture the frame after typing"
expect_block "$RUN/frame-typing-b.png" green "typing while scrolled up"
moved=$(frame_difference "$RUN/frame-typing-a.png" "$RUN/frame-typing-b.png" 2>/dev/null)
if [ "${moved:-0}" -gt 200 ]; then
  echo "    the view returned to the input line ($moved pixels differ)"
else
  note "typing while scrolled up did not return to the end ($moved pixels differ)"
  fi

echo "==> phase 6: back at the end, new output is followed again"
for i in 1 2 3; do
  wtype -s 200 -M shift -k Page_Down -m shift
  sleep 0.3
  done
grim "$RUN/frame-back-a.png" 2>>"$RUN/grim.log" || note "grim could not capture the end frame"
type_line 'following'
grim "$RUN/frame-back-b.png" 2>>"$RUN/grim.log" || note "grim could not capture the followed frame"
expect_block "$RUN/frame-back-b.png" green "new output at the end"
moved=$(frame_difference "$RUN/frame-back-a.png" "$RUN/frame-back-b.png" 2>/dev/null)
if [ "${moved:-0}" -gt 200 ]; then
  echo "    the new line appeared at the end ($moved pixels differ)"
else
  note "the view did not follow the new output ($moved pixels differ)"
  fi
alive || note "the application ended during the scroll checks"

echo "==> phase 7: lines printed after the overflow land under each other"
kill "$app_pid" 2>/dev/null; wait "$app_pid" 2>/dev/null; app_pid=""
"$BIN" --execute /bin/sh -c '
n=0; while [ $n -lt 120 ]; do printf "\033[42mGRN%03d\033[0m\n" $n; n=$((n+1)); done
sleep 1; printf "\033[41mRED\033[0m\n"
sleep 1; printf "\033[44mBLUE\033[0m\n"
sleep 1; printf "\033[43mYELLOW\033[0m\n"
sleep 300
' >"$RUN/app2.log" 2>&1 &
app_pid=$!
if ! wait_title "FoxTerm - Terminal" 80; then
  note "no FoxTerm window appeared for phase 7"
else
  sleep 4.5
  grim "$RUN/frame-rows.png" 2>>"$RUN/grim.log" || note "grim could not capture the row frame"
  rows=$(python3 - "$RUN/frame-rows.png" <<'PY'
import sys
from PIL import Image
im=Image.open(sys.argv[1]).convert("RGB")
w,h=im.size
px=im.load()
def first(test):
    for y in range(30,h):
        for x in range(4,300):
            if test(*px[x,y]): return y
    return -1
red=first(lambda r,g,b: r>100 and g<70 and b<70)
blue=first(lambda r,g,b: b>100 and r<70 and g<90)
yellow=first(lambda r,g,b: r>130 and g>110 and b<70)
print(red,blue,yellow,h)
PY
)
  read -r red blue yellow height <<<"$rows"
  if [ "${red:--1}" -lt 0 ] || [ "${blue:--1}" -lt 0 ] || [ "${yellow:--1}" -lt 0 ]; then
    note "a printed line is missing from the grid (red $red, blue $blue, yellow $yellow)"
  else
    d1=$((blue-red)); d2=$((yellow-blue))
    if [ "$d1" -ge 14 ] && [ "$d1" -le 24 ] && [ "$d1" -eq "$d2" ]; then
      echo "    the red, blue and yellow lines are $d1 px apart, one row each"
    else
      note "the printed lines are not on consecutive rows (red $red, blue $blue, yellow $yellow)"
      fi
    if [ "$yellow" -ge $((height-80)) ]; then
      echo "    the last line sits at the bottom of the grid (y $yellow of $height)"
    else
      note "the last printed line is in the middle of the grid (y $yellow of $height)"
      fi
    fi
  alive || note "the application ended during phase 7"
  fi

echo "==> phase 8: a full-screen program starts at the first row"
# vim enters the alternate screen with \e[?1049h then \e[H\e[2J and paints its
# first line at row 1.  The shell's scrollback must not be painted on that
# screen: the row above the first line used to be the last scrollback row, which
# is what looked like a leftover line in vim.
kill "$app_pid" 2>/dev/null; wait "$app_pid" 2>/dev/null; app_pid=""
"$BIN" --execute /bin/sh -c '
n=0; while [ $n -lt 60 ]; do printf "\033[42mGRN%03d\033[0m\n" $n; n=$((n+1)); done
printf "\033[?1049h\033[H\033[2J\033[1;1H"
printf "\033[44mALT TOP\033[0m\n"
n=0; while [ $n -lt 5 ]; do printf "\033[44mALT%03d\033[0m\n" $n; n=$((n+1)); done
sleep 300
' >"$RUN/app3.log" 2>&1 &
app_pid=$!
if ! wait_title "FoxTerm - Terminal" 80; then
  note "no FoxTerm window appeared for phase 8"
else
  sleep 2
  grim "$RUN/frame-alt.png" 2>>"$RUN/grim.log" || note "grim could not capture the alternate screen"
  alt=$(python3 - "$RUN/frame-alt.png" <<'PY'
import sys
from PIL import Image
im=Image.open(sys.argv[1]).convert("RGB")
w,h=im.size
data=im.tobytes()
red=green=blue=0
firstblue=-1
for y in range(h):
    for x in range(w):
        i=(y*w+x)*3
        r=data[i]; g=data[i+1]; b=data[i+2]
        if r>100 and g<70 and b<70: red+=1
        elif g>100 and r<70 and b<90: green+=1
        elif b>100 and r<70 and g<90:
            blue+=1
            # the tab strip carries a blue accent line; the grid starts below it
            if firstblue<0 and y>30: firstblue=y
print(red,green,blue,firstblue)
PY
)
  read -r red green blue firstblue <<<"$alt"
  if [ "${green:-0}" -lt 20 ] && [ "${red:-0}" -lt 20 ]; then
    echo "    no row of the primary screen is painted on the alternate screen"
  else
    note "the primary screen shows through on the alternate screen (red $red, green $green)"
    fi
  if [ "${blue:-0}" -gt 200 ]; then
    echo "    the full-screen program is drawn ($blue blue pixels)"
  else
    note "the alternate screen is empty ($blue blue pixels)"
    fi
  if [ "${firstblue:--1}" -ge 0 ] && [ "${firstblue:--1}" -le 50 ]; then
    echo "    its first line is at the top of the grid (y $firstblue)"
  else
    note "its first line is not at the top of the grid (y $firstblue)"
    fi
  alive || note "the application ended on the alternate screen"
  fi

if [ "$fail" -ne 0 ]; then
  echo "FAIL: see $RUN/app.log" >&2
  exit 1
  fi
echo "PASS: output that overflows the grid follows, scrolls back and holds its place"
exit 0
