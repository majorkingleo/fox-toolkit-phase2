#!/usr/bin/env bash
#
# FoxTerm gate: session recording and the session history viewer.
#
# Verifies that a running session writes a transcript to its session directory
# and that the viewer opens it:
#
#   1. a script prints 120 shell lines, enters and leaves the alternate screen,
#      reports a title and directory and exits with status 5; the log contains
#      the shell lines and the alternate-screen markers with their time span,
#      but none of the full-screen program's contents
#   2. a launch with --no-session-log creates no session file
#   3. Ctrl+Shift+H opens the non-modal Session History window
#
#   ./scripts/gate-wayland-foxterm-history.sh
#   ./scripts/gate-wayland-foxterm-history.sh --bin=FILE --build=DIR
#
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

BUILD=tmp/build-fox2-wayland
BIN=
RUN=tmp/sway-foxterm-history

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
for tool in sway swaymsg wtype python3; do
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
mkdir -p "$HOME/.config"
cat >"$HOME/.config/FoxTerm.rc" <<RC
[SETTINGS]
activeProfile=default

[PROFILE.default]
name=Default
shell=/bin/sh
term=xterm-256color
kind=1
encoding=UTF-8
scrollback=10000
cursor=0
closeonexit=true
confirm=false
RC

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

fail=0
note(){
  echo "FAIL: $*" >&2
  fail=1
  }

cat >"$RUN/script.sh" <<'SH'
#!/bin/sh
i=0
while [ $i -lt 120 ]; do
  printf 'shell line %03d\n' "$i"
  i=$((i+1))
done
printf '\033]0;HistoryGate\007'
printf '\033]7;/tmp\007'
printf '\033[?1049h'
printf 'FULLSCREEN-CONTENT-MUST-NOT-LOG\n'
sleep 0.2
printf '\033[?1049l'
printf 'after alternate screen\n'
sleep 0.1
exit 5
SH
chmod 700 "$RUN/script.sh"

# --- Phase 1: record one session --------------------------------------------
echo "==> phase 1: record a session transcript"
sessions="$RUN/sessions"
mkdir -p "$sessions"
FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" --session-log-dir "$sessions" --execute "$RUN/script.sh" >"$RUN/app1.log" 2>&1 &
app_pid=$!
wait_exit 120 || note "recording process did not exit"
if python3 - "$sessions" <<'PY'
import glob,os,struct,sys,zlib
root=sys.argv[1]
dirs=[d for d in glob.glob(root+'/*') if os.path.isdir(d)]
if len(dirs)!=1:
    print("FAIL: expected one session directory, got %d" % len(dirs)); sys.exit(1)
sd=dirs[0]
meta={}
for line in open(sd+'/session.meta'):
    if '=' in line:
        k,v=line.rstrip('\n').split('=',1); meta[k]=v
fail=0
if meta.get('title')!='HistoryGate':
    print("FAIL: title is %r" % meta.get('title')); fail=1
if meta.get('cwd')!='/tmp':
    print("FAIL: cwd is %r" % meta.get('cwd')); fail=1
if meta.get('exit')!='5':
    print("FAIL: exit is %r" % meta.get('exit')); fail=1
if 'end' not in meta:
    print("FAIL: no end time"); fail=1
records=[]
segs=sorted(glob.glob(sd+'/*.seg'))
if not segs:
    print("FAIL: no segment files"); sys.exit(1)
for seg in segs:
    data=open(seg,'rb').read()
    if data[:4]!=b'FXTL':
        print("FAIL: segment magic"); fail=1; break
    off=20
    while off+44<=len(data):
        hdr=data[off:off+44]; off+=44
        if hdr[:4]!=b'BLK1':
            print("FAIL: block magic"); fail=1; break
        method=hdr[4]
        stored,raw,crc=struct.unpack_from('<III',hdr,8)
        first=struct.unpack_from('<Q',hdr,20)[0]
        recs=struct.unpack_from('<I',hdr,36)[0]
        if off+stored>len(data):
            print("FAIL: truncated block"); fail=1; break
        payload=data[off:off+stored]; off+=stored
        try:
            rawb=zlib.decompress(payload) if method==1 else payload
        except Exception:
            print("FAIL: inflate"); fail=1; break
        pos=[0]; prev=first
        def varint():
            v=0; sh=0
            while True:
                b=rawb[pos[0]]; pos[0]+=1
                v|=(b&0x7f)<<sh
                if not b&0x80: return v
                sh+=7
        for _ in range(recs):
            kind=rawb[pos[0]]; pos[0]+=1
            d=varint(); l=varint(); t=prev+d; prev=t
            txt=rawb[pos[0]:pos[0]+l].decode('utf-8','replace'); pos[0]+=l
            records.append((kind,t,txt))
texts=[txt for k,t,txt in records]
if 'shell line 000' not in texts or 'shell line 119' not in texts:
    print("FAIL: shell lines missing"); fail=1
if 'after alternate screen' not in texts:
    print("FAIL: line after full-screen program missing"); fail=1
if any('FULLSCREEN-CONTENT-MUST-NOT-LOG' in t for t in texts):
    print("FAIL: full-screen content was logged"); fail=1
alts=[(k,t,txt) for k,t,txt in records if k in (2,3)]
if len(alts)!=2 or alts[0][0]!=2 or alts[1][0]!=3:
    print("FAIL: alternate-screen markers missing: %r" % (alts,)); fail=1
elif alts[1][1]-alts[0][1] < 120:
    print("FAIL: alternate-screen marker span is too short"); fail=1
if any(k==8 for k,t,txt in records)==False:
    print("FAIL: end record missing"); fail=1
print("    recorded %d records in %d block file(s), no full-screen content" % (len(records),len(segs)))
sys.exit(fail)
PY
then
  echo "    transcript, markers and metadata verified"
else
  note "session transcript check failed"
  fi

# --- Phase 2: --no-session-log leaves no file -------------------------------
echo "==> phase 2: --no-session-log writes nothing"
nosessions="$RUN/nosessions"
mkdir -p "$nosessions"
FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" --session-log-dir "$nosessions" --no-session-log --execute /bin/sh -c "printf 'quiet\n'; sleep 0.2; exit 0" >"$RUN/app2.log" 2>&1 &
app_pid=$!
wait_exit 100 || note "no-log process did not exit"
if [ -z "$(find "$nosessions" -mindepth 1 -print -quit 2>/dev/null)" ]; then
  echo "    no session directory created"
else
  note "--no-session-log still created files"
  fi

# --- Phase 3: history viewer opens ------------------------------------------
echo "==> phase 3: Session History opens"
FOX_WAYLAND_DUMP="$RUN/dump" "$BIN" --session-log-dir "$sessions" --execute /bin/sh -c "sleep 30" >"$RUN/app3.log" 2>&1 &
app_pid=$!
if wait_title "FoxTerm" 80; then
  sleep 0.3
  wtype -s 100 -k Shift_L 2>/dev/null || true
  wtype -s 250 -M ctrl -M shift -k h -m shift -m ctrl 2>/dev/null || true
  if wait_title "Session History" 80; then
    echo "    Session History window opened"
  else
    note "Session History window did not open"
    fi
else
  note "history process window did not appear"
  fi
kill "$app_pid" 2>/dev/null
wait_exit 50 || true

if [ "$fail" -ne 0 ]; then
  echo "FAIL" >&2
  exit 1
  fi
echo "PASS"
exit 0
