#!/usr/bin/env bash
set -euo pipefail
umask 077
sdk="${ANDROID_HOME:?}/build-tools/35.0.0"
jar="$ANDROID_HOME/platforms/android-35/android.jar"
ndk="${ANDROID_NDK_HOME:?}"
cxx="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android24-clang++"
root="$(pwd)"
out="$root/build/native-probe"
work="$(mktemp -d "${RUNNER_TEMP:-/tmp}/cv-probe.XXXXXXXX")"
trap 'rm -rf "$work"' EXIT
mkdir -p "$out" "$work/classes" "$work/dex" "$work/lib/arm64-v8a"
test -s native_probe/assets/fixture.bin
test -s native_probe/assets/replay.bin
test -s native_probe/assets/live_frames.bin
"$cxx" -std=c++17 -O3 -Wall -Wextra -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 native_probe/renderer.cpp -o "$work/lib/arm64-v8a/libcv_renderer.so" -lGLESv3 -lEGL
javac --release 8 -classpath "$jar" -d "$work/classes" native_probe/java/com/dpsmpx/craftyvehicles/renderprobe/ProbeActivity.java
mapfile -t classes < <(find "$work/classes" -name '*.class')
"$sdk/d8" --min-api 24 --lib "$jar" --output "$work/dex" "${classes[@]}"
"$sdk/aapt2" link -I "$jar" --manifest native_probe/AndroidManifest.xml -A native_probe/assets -o "$work/unsigned.apk"
(cd "$work/dex" && zip -q "$work/unsigned.apk" classes.dex)
(cd "$work" && zip -q "$work/unsigned.apk" lib/arm64-v8a/libcv_renderer.so)
"$sdk/zipalign" -P 16 -f 4 "$work/unsigned.apk" "$work/aligned.apk"
for name in KEYSTORE_BASE64 KEYSTORE_PASSWORD KEY_ALIAS KEY_PASSWORD; do test -n "${!name:-}"; done
printf '%s' "$KEYSTORE_BASE64" | base64 --decode > "$work/release.keystore"
unset KEYSTORE_BASE64
"$sdk/apksigner" sign --ks "$work/release.keystore" --ks-key-alias "$KEY_ALIAS" --ks-pass env:KEYSTORE_PASSWORD --key-pass env:KEY_PASSWORD --out "$out/CraftyVehicles-native-probe.apk" "$work/aligned.apk"
"$sdk/apksigner" verify --verbose --print-certs "$out/CraftyVehicles-native-probe.apk" > "$work/verify.txt"
actual="$(sed -n 's/^Signer #1 certificate SHA-256 digest: //p' "$work/verify.txt" | tr '[:upper:]' '[:lower:]')"
printf 'Certificate SHA-256: %s\n' "$actual" > "$out/signing-certificate-native.txt"
cmp build/signing-certificate.txt "$out/signing-certificate-native.txt"
"$sdk/zipalign" -c -P 16 4 "$out/CraftyVehicles-native-probe.apk"
"$sdk/aapt" dump badging "$out/CraftyVehicles-native-probe.apk" > "$work/badging.txt"
grep -E "^package: name='com\.dpsmpx\.craftyvehicles\.renderprobe' versionCode='40' versionName='0\.1\.0-alpha\.18'" "$work/badging.txt"
grep -Fx "native-code: 'arm64-v8a'" "$work/badging.txt"
(cd "$out" && sha256sum CraftyVehicles-native-probe.apk > SHA256SUMS-native.txt)
echo "Standalone native renderer probe signed and verified."
