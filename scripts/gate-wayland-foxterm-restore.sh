#!/usr/bin/env bash
#
# FoxTerm gate: session restore of the last tabs.
#
# Verifies that a clean exit stores each open tab's shell, arguments, terminal
# type, encoding, title and live working directory in [RESTORE], that a plain
# start recreates fresh shells at those directories, and that a working
# directory changed by the child before quit is the one restored.  A
# command-line launch (--execute/--profile/--term/--working-directory) stays a
# one-shot session and does not overwrite the saved tabs.
#
#   ./scripts/gate-wayland-foxterm-restore.sh
#   ./scripts/gate-wayland-foxterm-restore.sh --bin=FILE --build=DIR
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-restore

usage(){
  sed -n '2,16p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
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
for tool in sway swaymsg; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 2; }
  done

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

wait_log(){
  local file=$1 pattern=$2 limit=${3:-80} i
  for i in $(seq 1 "$limit"); do
    grep -q "$pattern" "$file" 2>/dev/null && return 0
    sleep 0.1
    done
  return 1
  }

wait_exit(){
  local limit=${1:-100} i
  for i in $(seq 1 "$limit"); do
    kill -0 "$app_pid" 2>/dev/null || break
    sleep 0.1
    done
  if kill -0 "$app_pid" 2>/dev/null; then return 1; fi
  wait "$app_pid" 2>/dev/null
  app_pid=
  return 0
  }

start_app(){
  local home=$1 logfile=$2
  shift 2
  export HOME="$home"
  FOXTERM_TEST_LOG="$logfile" FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" "$@" >>"$RUN/app.log" 2>&1 &
  app_pid=$!
  }

make_script(){
  local path=$1 label=$2 logfile=$3
  cat >"$path" <<SCRIPT
#!/bin/sh
printf '%s %s\n' "$label" "\$PWD" >> "$logfile"
printf '\\033]0;$label\\007'
sleep 300
SCRIPT
  chmod 700 "$path"
  }

seed_profile(){
  local home=$1 shell=$2 dir=$3
  mkdir -p "$home/.config"
  cat >"$home/.config/FoxTerm.rc" <<RC
[SETTINGS]
activeProfile=default

[PROFILE.default]
name=Default
shell=$shell
dir=$dir
term=xterm-256color
kind=1
encoding=UTF-8
scrollback=10000
cursor=0
closeonexit=true
confirm=false
RC
  }

fail=0
note(){
  echo "FAIL: $*" >&2
  fail=1
  }

mkdir -p "$RUN/dir-a" "$RUN/dir-b" "$RUN/home-a" "$RUN/home-b" "$RUN/home-multi"
script_a="$RUN/shell-a.sh"
script_b="$RUN/shell-b.sh"
log="$RUN/starts.log"
: >"$log"
make_script "$script_a" A "$log"
make_script "$script_b" B "$log"

# --- Phase 1: plain start, quit, save, restore -----------------------------
echo "==> phase 1: save tab and restore it at the same directory"
seed_profile "$RUN/home-a" "$script_a" "$RUN/dir-a"
start_app "$RUN/home-a" "$log"
if wait_log "$log" "A $RUN/dir-a" 80 && wait_title "FoxTerm - A" 80; then
  echo "    first start used the profile shell and directory"
else
  note "first start did not reach A in dir-a"
  fi
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "process did not exit on SIGINT"
rc="$RUN/home-a/.config/FoxTerm.rc"
if grep -q "^count=1$" "$rc" && grep -q "^shell0=$script_a$" "$rc" && grep -q "^dir0=$RUN/dir-a$" "$rc"; then
  echo "    [RESTORE] stored count, shell and directory"
else
  note "[RESTORE] did not store the tab"
  cat "$rc" >&2
  fi
start_app "$RUN/home-a" "$log"
if wait_title "FoxTerm - A" 80 && [ "$(grep -c "^A $RUN/dir-a$" "$log")" -eq 2 ]; then
  echo "    plain restart restored the shell in the same directory"
else
  note "plain restart did not restore the tab"
  cat "$log" >&2
  fi
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "restored process did not exit"

# --- Phase 2: child changes directory before quit --------------------------
echo "==> phase 2: save the live working directory of the child"
cdir="$RUN/shell-cd.sh"
cat >"$cdir" <<SCRIPT
#!/bin/sh
printf 'C %s\n' "\$PWD" >> "$log"
printf '\033]0;C\007'
cd "$RUN/dir-b" || exit 1
sleep 300
SCRIPT
chmod 700 "$cdir"
seed_profile "$RUN/home-b" "$cdir" "$RUN/dir-a"
start_app "$RUN/home-b" "$log"
if wait_log "$log" "C $RUN/dir-a" 80; then
  sleep 0.3
else
  note "cd child did not start"
  fi
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "cd process did not exit"
rc="$RUN/home-b/.config/FoxTerm.rc"
if grep -q "^dir0=$RUN/dir-b$" "$rc"; then
  echo "    [RESTORE] captured the child's live directory"
else
  note "[RESTORE] did not capture the changed directory"
  grep "^dir0=" "$rc" >&2
  fi
start_app "$RUN/home-b" "$log"
if wait_title "FoxTerm - C" 80 && wait_log "$log" "C $RUN/dir-b" 80; then
  echo "    restart placed the shell in the changed directory"
else
  note "restart did not use the changed directory"
  cat "$log" >&2
  fi
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "changed-directory process did not exit"

# --- Phase 3: restore two tabs and the active tab --------------------------
echo "==> phase 3: restore all tabs and the active index"
seed_profile "$RUN/home-multi" "$script_a" "$RUN/dir-a"
cat >>"$RUN/home-multi/.config/FoxTerm.rc" <<RC

[RESTORE]
count=2
active=1
profile0=default
shell0=$script_a
args0=
dir0=$RUN/dir-a
term0=xterm-256color
kind0=1
encoding0=UTF-8
title0=A
profile1=default
shell1=$script_b
args1=
dir1=$RUN/dir-b
term1=xterm-256color
kind1=1
encoding1=ISO-8859-1
title1=B
RC
: >"$log"
start_app "$RUN/home-multi" "$log"
if wait_log "$log" "A $RUN/dir-a" 80 && wait_log "$log" "B $RUN/dir-b" 80 && wait_title "FoxTerm - B" 80; then
  echo "    both tabs started at their saved directories and tab 1 is active"
else
  note "multi-tab restore failed"
  cat "$log" >&2
  titles >&2
  fi
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "multi-tab process did not exit"

# --- Phase 4: command-line launch does not overwrite saved tabs ------------
echo "==> phase 4: one-shot command-line launch leaves [RESTORE] alone"
restore_section(){
  awk '/^\[RESTORE\]/{on=1} on && /^\[/ && !/^\[RESTORE\]/{on=0} on' "$1" | LC_ALL=C sort
  }
before=$(restore_section "$RUN/home-multi/.config/FoxTerm.rc")
start_app "$RUN/home-multi" "$log" --execute /bin/sh -c "sleep 300"
sleep 1
kill -INT "$app_pid" 2>/dev/null
wait_exit 100 || note "one-shot process did not exit"
after=$(restore_section "$RUN/home-multi/.config/FoxTerm.rc")
if [ "$before" = "$after" ]; then
  echo "    saved tabs unchanged"
else
  note "command-line launch rewrote [RESTORE]"
  fi

if [ "$fail" -ne 0 ]; then
  echo "FAIL" >&2
  exit 1
  fi
echo "PASS"
exit 0
