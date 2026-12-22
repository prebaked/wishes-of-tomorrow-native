#!/bin/bash
# macOS data-assembly shim: GNU as (x86_64-elf) reads the GNU-dialect data
# (macros, .if, named args), producing an ELF x86_64 object; then
# elf_to_flat.py converts it to an x86_64 Mach-O relocatable object that the
# x86_64 macOS link (Rosetta) can use. This mirrors the project's designed
# Linux->macho data path, run natively.
set -euo pipefail
AS=/opt/homebrew/bin/x86_64-elf-as
FLAT="$(dirname "$0")/../platform/build_glue/elf_to_flat.py"
out=""
inf="/dev/stdin"
defs=""
includes=""
i=1
while [ $i -le "$#" ]; do
  eval "arg=\${$i}"
  case "$arg" in
    --64|--32|--noexecstack) ;;
    --defsym) i=$((i+1)); eval "defs+=(\"--defsym=\${$i}\")" ;;
    --defsym=*) defs="$defs $arg" ;;
    -o) i=$((i+1)); eval "out=\${$i}" ;;
    -I) i=$((i+1)); eval "includes+=(\"-I\${$i}\")" ;;
    -I*) includes="$includes $arg" ;;
    -*) ;;
    *) inf="$arg" ;;
  esac
  i=$((i+1))
done
[ -n "$out" ] || exit 2
tmpelf="${out%.o}.elf.o"
# 1) GNU as: x86_64 ELF object
"$AS" --64 $defs $includes -o "$tmpelf" "$inf"
# 2) convert ELF -> x86_64 Mach-O through the project's flat listing
flatdir="${out}.flatdir"
mkdir -p "$flatdir"
python3 -I "$FLAT" --target macho-x86_64 --symbols "$flatdir/syms.txt" --output "${flatdir}/body.s" "$tmpelf" >/dev/null 2>"$flatdir/flat.log" || {
  cat "$flatdir/flat.log" >&2; exit 3
}
clang -arch x86_64 -mmacosx-version-min=13.0 -c -x assembler "${flatdir}/body.s" -o "$out"
rm -rf "$flatdir"
