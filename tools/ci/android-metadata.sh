#!/usr/bin/env bash
# Read and validate the single Android preset; compare actual APK metadata separately.
# No signing credentials are read by this helper.
set -euo pipefail

fail() { printf '::error::%s\n' "$*" >&2; exit 1; }

preset_value() {
  local key="$1" file="$2"
  awk -v key="$key" '
    /^\[/ { section=$0 }
    section=="[preset.0.options]" && index($0,key "=")==1 {
      count++; value=substr($0,length(key)+2)
    }
    END { if(count!=1 || value=="") exit 1; print value }
  ' "$file"
}

read_metadata() {
  local preset="$1"
  [[ -f "$preset" ]] || fail "Android export preset missing"
  code="$(preset_value version/code "$preset")" || fail "Expected one version/code in Android preset"
  name="$(preset_value version/name "$preset")" || fail "Expected one version/name in Android preset"
  package="$(preset_value package/unique_name "$preset")" || fail "Expected one package/unique_name in Android preset"
  [[ "$code" =~ ^[1-9][0-9]{0,9}$ ]] && (( 10#$code <= 2100000000 )) || fail "Invalid Android versionCode"
  [[ "$name" =~ ^\"[0-9A-Za-z][0-9A-Za-z.+_-]*\"$ ]] || fail "Invalid Android versionName"
  name="${name:1:${#name}-2}"
  [[ "$package" == '"com.dpsmpx.craftyvehicles"' ]] || fail "Unexpected Android package identity"
  package="${package:1:${#package}-2}"
  [[ "$(preset_value architectures/arm64-v8a "$preset")" == true ]] || fail "ARM64 must be enabled"
  local arch
  for arch in armeabi-v7a x86 x86_64; do
    [[ "$(preset_value "architectures/$arch" "$preset")" == false ]] || fail "Unexpected Android architecture: $arch"
  done
}

read_metadata "${1:-export_presets.cfg}"
if [[ $# -ge 2 ]]; then
  badging="$2"
  [[ -f "$badging" ]] || fail "APK badging missing"
  # Compare literal fields and exact ABI list; versionName is not a regex.
  awk -v package="$package" -v code="$code" -v name="$name" '
    /^package: / {
      count++
      if ($2=="name=\x27" package "\x27" && $3=="versionCode=\x27" code "\x27" && $4=="versionName=\x27" name "\x27") match_package++
    }
    /^native-code:/ { abi++; if ($0=="native-code: \x27arm64-v8a\x27" || $0=="native-code: \x27arm64-v8a\x27 ") match_abi++ }
    END { exit !(count==1 && match_package==1 && abi==1 && match_abi==1) }
  ' "$badging" || fail "APK metadata mismatch (expected $package, code $code, name $name, ARM64 only)"
  printf 'APK metadata verified: %s %s (%s), arm64-v8a\n' "$package" "$name" "$code"
else
  printf 'Android export metadata: %s %s (%s), arm64-v8a\n' "$package" "$name" "$code"
fi
