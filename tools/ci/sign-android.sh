#!/usr/bin/env bash
set -euo pipefail
umask 077
for name in KEYSTORE_BASE64 KEYSTORE_PASSWORD KEY_ALIAS KEY_PASSWORD; do
  if [[ -z "${!name:-}" ]]; then
    echo "::error::Required signing secret is missing: $name"
    exit 1
  fi
done
work="$(mktemp -d "${RUNNER_TEMP:-/tmp}/crafty-sign.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
printf '%s' "$KEYSTORE_BASE64" | base64 --decode > "$work/release.keystore"
unset KEYSTORE_BASE64
test -s "$work/release.keystore"
sdk="${ANDROID_HOME:?Android SDK is required}/build-tools/35.0.0"
keytool -exportcert -keystore "$work/release.keystore" -storepass:env KEYSTORE_PASSWORD -alias "$KEY_ALIAS" > "$work/cert.der"
test -s "$work/cert.der"
expected="$(sha256sum "$work/cert.der" | cut -d' ' -f1)"
"$sdk/zipalign" -P 16 -f 4 build/CraftyVehicles-unsigned.apk "$work/aligned.apk"
"$sdk/apksigner" sign --ks "$work/release.keystore" --ks-key-alias "$KEY_ALIAS" \
  --ks-pass env:KEYSTORE_PASSWORD --key-pass env:KEY_PASSWORD \
  --out build/CraftyVehicles-release.apk "$work/aligned.apk"
unset KEYSTORE_PASSWORD KEY_PASSWORD KEY_ALIAS
"$sdk/zipalign" -c -P 16 4 build/CraftyVehicles-release.apk
"$sdk/apksigner" verify --verbose --print-certs build/CraftyVehicles-release.apk > "$work/verify.txt"
actual="$(sed -n 's/^Signer #1 certificate SHA-256 digest: //p' "$work/verify.txt" | tr '[:upper:]' '[:lower:]')"
if [[ "$expected" != "$actual" ]] || [[ "$(grep -c 'certificate SHA-256 digest:' "$work/verify.txt")" != 1 ]]; then
  echo "::error::APK signing certificate mismatch"
  exit 1
fi
"$sdk/aapt" dump badging build/CraftyVehicles-release.apk > "$work/badging.txt"
grep -q "^package: name='com.dpsmpx.craftyvehicles' versionCode='14' versionName='0.1.0-alpha.1'" "$work/badging.txt"
grep -q "^native-code: 'arm64-v8a'" "$work/badging.txt"
printf 'Certificate SHA-256: %s\n' "$actual" > build/signing-certificate.txt
(cd build && sha256sum CraftyVehicles-release.apk > SHA256SUMS.txt)
rm -f build/CraftyVehicles-unsigned.apk
echo "Release APK signature, package, version and alignment verified."
