#!/bin/bash
# Builds Windows CE programs for MIPS with a normal clang and tools/celd.py. No Microsoft tools, no virtual machine.
#   ./build.sh                 all samples
#   ./build.sh hello window    only these
# A program is a folder in samples/ with .c files. Its settings, if any, are in build.cfg next to them:
#   KIND=dll            a DLL instead of an EXE              EXPORTS="a b"   the functions it offers
#   ENTRY=name          start function (default: entry)      IMPORT_DLLS="toolhelp.dll"   more DLLs than coredll.dll (needs ordinals/<dll>.txt)
#   ARCH=mips32         for MIPS32 processors only (default: mips2, runs on everything Windows CE 6 for MIPS runs on)
#   DECODER=1           adds the H.264 decoder (MIPS32 only)
#   SRCS="aa/x.c ..."   more source files, from anywhere    MOREFLAGS="-I..."   compiler options for this program only
# CLANG=/path/to/clang picks a compiler. XFLAGS="-DSOMETHING" adds compiler options.
set -euo pipefail
cd "$(dirname "$0")"
if [ -z "${CLANG:-}" ]; then
  for c in /opt/homebrew/opt/llvm/bin/clang /usr/local/opt/llvm/bin/clang clang $(ls /usr/bin/clang-* 2>/dev/null | grep -E 'clang-[0-9]+$' || true); do      # Apple's own clang has no MIPS
    if command -v "$c" >/dev/null && "$c" --print-targets 2>/dev/null | grep -qw mipsel; then CLANG=$c; break; fi
  done
fi
[ -n "${CLANG:-}" ] || { echo "No clang with MIPS support found. macOS: brew install llvm. Debian/Ubuntu: apt install clang"; exit 1; }
CFLAGS="--target=mipsel-unknown-none-elf -mabi=32 -msoft-float -mno-abicalls -fno-pic -mno-gpopt -G0 -ffreestanding -fno-builtin -fshort-wchar \
 -mno-check-zero-division -Os -Wall -Wextra -Wno-unused-parameter -ffunction-sections -fdata-sections -fno-stack-protector \
 -fno-asynchronous-unwind-tables -fno-unwind-tables -Iinclude -Idecoder -Icarplay ${XFLAGS:-}"
[ $# -gt 0 ] || set -- $(ls samples)
for t in "$@"; do
  KIND=exe; ENTRY=entry; EXPORTS=""; IMPORT_DLLS=""; ARCH=mips2; DECODER=""; SRCS=""; MOREFLAGS=""
  [ -f "samples/$t/build.cfg" ] && . "samples/$t/build.cfg"
  o=build/obj/$t; mkdir -p "$o"; objs=()
  if [ -n "$DECODER" ]; then
    ARCH=mips32
    "$CLANG" $CFLAGS -march=mips32 -w $(cat decoder/h264.flags) -c decoder/h264sw.c -o "$o/h264sw.o"
    "$CLANG" $CFLAGS -march=mips32 -c decoder/h264_mips.S -o "$o/h264_mips.o"
    "$CLANG" $CFLAGS -march=mips32 -O2 -c decoder/yuv565.c -o "$o/yuv565.o"
    objs+=("$o/h264_mips.o" "$o/h264sw.o" "$o/yuv565.o")
  fi
  for f in samples/$t/*.c $SRCS; do n=$o/$(basename "${f%.c}").o; "$CLANG" $CFLAGS $MOREFLAGS -march=$ARCH -c "$f" -o "$n"; objs+=("$n"); done
  args=(-o "build/$t.$KIND" --entry "$ENTRY" --map "$o/$t.map")
  [ "$KIND" = dll ] && args+=(--dll)
  [ -n "$DECODER" ] && args+=(--order decoder/h264.order)
  for e in $EXPORTS; do args+=(--export "$e"); done
  for d in $IMPORT_DLLS; do args+=(--import-dll "$d"); done
  python3 -I tools/celd.py "${args[@]}" "${objs[@]}"
done
