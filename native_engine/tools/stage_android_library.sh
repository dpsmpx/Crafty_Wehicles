#!/usr/bin/env bash
# Only stage a copy; keep the original Release ELF for diagnostics.
set -euo pipefail
export LC_ALL=C
objcopy="${1:?llvm-objcopy required}"
source="${2:?source ELF required}"
output="${3:?destination ELF required}"
[[ "$source" != "$output" && ! -e "$output" ]]
test -s "$source"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
"$objcopy" --strip-debug "$source" "$output"
test -s "$output"
# Compare load layout, dynamic imports/relocations metadata and exported symbols.
readelf -W -l -d --dyn-syms "$source" > "$work/before.txt"
readelf -W -l -d --dyn-syms "$output" > "$work/after.txt"
cmp "$work/before.txt" "$work/after.txt"
readelf -SW "$output" > "$work/sections.txt"
if grep -Eq '[[:space:]]\.(debug|zdebug)[^[:space:]]*[[:space:]]' "$work/sections.txt"; then
    echo 'Unexpected debug section in staged ELF' >&2; exit 1
fi
before="$(stat -c %s "$source")"
after="$(stat -c %s "$output")"
(( after <= before ))
printf 'Staged %s: %s -> %s bytes (removed %s)\n' "$(basename "$output")" "$before" "$after" "$((before-after))"
