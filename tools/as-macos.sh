#!/bin/sh
# macOS shim for GNU-as-style invocations. clang's integrated assembler does
# not accept GNU's --64/--noexecstack/--defsym, so strip those and reach the
# integrated assembler. --defsym NAME=VALUE becomes a .set directive prepended
# to the input. Any -I include dirs are passed through for .include lookup.
set -e
defs=""
input=""
output=""
includes=""
i=1
while [ $i -le "$#" ]; do
  eval "arg=\${$i}"
  case "$arg" in
    --64|--32|--noexecstack) ;;
    --defsym)
      i=$((i+1))
      eval "val=\${$i}"
      name=${val%%=*}
      value=${val#*=}
      defs="$defs .set $name, $value;" ;;
    --defsym=*)
      val=${arg#--defsym=}
      name=${val%%=*}
      value=${val#*=}
      defs="$defs .set $name, $value;" ;;
    -o)
      i=$((i+1))
      eval "output=\${$i}" ;;
    -I)
      i=$((i+1))
      eval "inc=\${$i}"
      includes="$includes -I$inc" ;;
    -I*) includes="$includes $arg" ;;
    -arch) i=$((i+1)) ;;
    -*) ;;
    *) input="$arg" ;;
  esac
  i=$((i+1))
done
[ -n "$input" ] || input="/dev/stdin"
[ -n "$output" ] || output="/dev/null"
tmp="$(mktemp "${TMPDIR:-/tmp}/as-macos.XXXXXX")"
trap 'rm -f "$tmp"' EXIT
if [ -n "$defs" ]; then
  printf '%s\n' "$defs" > "$tmp"
  cat "$input" >> "$tmp"
else
  cat "$input" > "$tmp"
fi
clang -arch arm64 -mmacosx-version-min=13.0 -x assembler -c $includes "$tmp" -o "$output"
