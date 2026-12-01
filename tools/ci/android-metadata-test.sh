#!/usr/bin/env bash
set -euo pipefail
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
helper=tools/ci/android-metadata.sh
preset="$work/preset.cfg"
badging="$work/badging.txt"
check() { bash "$helper" "$preset" "$badging" >/dev/null; }
reject() {
  if bash "$helper" "$preset" "$badging" >"$work/error.log" 2>&1; then
    echo "Expected rejection: $1" >&2
    exit 1
  fi
}
cp export_presets.cfg "$preset"
# Use future version and a dotted version name to catch both fixed-code and regex bugs.
sed -i 's/^version\/code=.*/version\/code=12345/;s/^version\/name=.*/version\/name="1.2.3-beta.4"/' "$preset"
printf "%s\n" "package: name='com.dpsmpx.craftyvehicles' versionCode='12345' versionName='1.2.3-beta.4' platformBuildVersionName='15'" "native-code: 'arm64-v8a'" > "$badging"
cp "$badging" "$work/good.txt"
cp "$preset" "$work/good.cfg"
check
sed -i "s/versionCode='12345'/versionCode='21'/" "$badging"
reject "stale version code"
cp "$work/good.txt" "$badging"
sed -i "s/1.2.3-beta.4/1X2X3-betaX4/" "$badging"
reject "version name mismatch"
cp "$work/good.txt" "$badging"
sed -i 's/com.dpsmpx.craftyvehicles/com.example.wrong/' "$badging"
reject "package mismatch"
cp "$work/good.txt" "$badging"
sed -i "s/'arm64-v8a'/'arm64-v8a' 'x86_64'/" "$badging"
reject "extra ABI"
cp "$work/good.txt" "$badging"
printf "%s\n" "native-code: 'arm64-v8a'" >> "$badging"
reject "duplicate ABI"
cp "$work/good.txt" "$badging"
sed -i '/^version\/code=/d' "$preset"
reject "missing version"
cp "$work/good.cfg" "$preset"
sed -i '/^version\/code=/p' "$preset"
reject "duplicate version"
cp "$work/good.cfg" "$preset"
sed -i 's/^version\/code=.*/version\/code=2147483648/' "$preset"
reject "oversized version code"
cp "$work/good.cfg" "$preset"
sed -i 's/^architectures\/x86_64=false/architectures\/x86_64=true/' "$preset"
reject "extra ABI in preset"
cp "$work/good.cfg" "$preset"
sed -i 's/com.dpsmpx.craftyvehicles/com.example.wrong/' "$preset"
reject "changed package in preset"
cp "$work/good.cfg" "$preset"
check
echo "Android metadata regression checks passed."
