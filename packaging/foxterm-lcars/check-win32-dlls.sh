#!/usr/bin/env bash
# Check that a Windows directory is self-contained: every DLL its .exe and .dll
# files import, apart from the ones Windows itself provides, has to be there.
#
#   check-win32-dlls.sh [--copy-from DIR]... DIRECTORY
#
# With --copy-from, missing DLLs are copied in from the given MinGW sysroot
# directories.  Without it the directory is only inspected, as a verification.
set -euo pipefail

copy_from=()
target=
while [ $# -gt 0 ]; do
  case "$1" in
    --copy-from)
      [ $# -gt 1 ] || { echo "error: --copy-from needs a directory" >&2; exit 2; }
      copy_from+=("$2"); shift ;;
    -h|--help) sed -n '2,10p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) echo "error: unknown option '$1'" >&2; exit 2 ;;
    *) target=$1 ;;
  esac
  shift
done

[ -n "$target" ] || { echo "error: no directory given" >&2; exit 2; }
[ -d "$target" ] || { echo "error: $target is not a directory" >&2; exit 2; }

OBJDUMP=${OBJDUMP:-x86_64-w64-mingw32-objdump}
command -v "$OBJDUMP" >/dev/null ||
  { echo "error: $OBJDUMP not found (MinGW binutils)" >&2; exit 1; }

is_system_dll() {
  local name
  name=$(printf '%s' "$1" | tr 'A-Z' 'a-z')
  case "$name" in
    api-ms-*|ext-ms-*|ucrtbase*|vcruntime*|msvcp*|concrt*) return 0 ;;
    kernel32.dll|user32.dll|gdi32.dll|gdiplus.dll|advapi32.dll|shell32.dll|\
    ole32.dll|oleaut32.dll|uuid.dll|comdlg32.dll|comctl32.dll|wsock32.dll|\
    ws2_32.dll|ws2help.dll|msimg32.dll|winspool.drv|imm32.dll|mpr.dll|\
    netapi32.dll|shlwapi.dll|version.dll|crypt32.dll|winmm.dll|setupapi.dll|\
    bcrypt.dll|rpcrt4.dll|ntdll.dll|kernelbase.dll|powrprof.dll|dwmapi.dll|\
    uxtheme.dll|d3d*.dll|dwrite.dll|dxgi.dll|winhttp.dll|wininet.dll|\
    iphlpapi.dll|secur32.dll|userenv.dll|wtsapi32.dll|msvcrt.dll|\
    msvcr*.dll|msvcirt.dll|shcore.dll|dbghelp.dll|psapi.dll)
      return 0 ;;
  esac
  return 1
}

imports() {
  local file=$1
  [ -f "$file" ] || return 0
  "$OBJDUMP" -p "$file" 2>/dev/null | sed -n 's/^\s*DLL Name: //p'
}

collect_imports() {
  for file in "$target"/*.exe "$target"/*.dll; do
    imports "$file"
  done | sort -u
}

status=0
round=0
while [ "$round" -lt 8 ]; do
  round=$((round + 1))
  copied=no
  for dll in $(collect_imports); do
    is_system_dll "$dll" && continue
    [ -f "$target/$dll" ] && continue
    for dir in "${copy_from[@]}"; do
      if [ -f "$dir/$dll" ]; then
        cp -f "$dir/$dll" "$target/"
        echo "   + $dll (from $dir)"
        copied=yes
        break
      fi
    done
  done
  [ "$copied" = no ] && break
done

for dll in $(collect_imports); do
  is_system_dll "$dll" && continue
  if [ ! -f "$target/$dll" ]; then
    echo "   missing $dll"
    status=1
  fi
done

if [ "$status" -eq 0 ]; then
  echo "   all imported DLLs are present"
else
  echo "error: $target would not start on Windows" >&2
fi
exit "$status"
