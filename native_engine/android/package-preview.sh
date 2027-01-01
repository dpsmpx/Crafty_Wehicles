#!/usr/bin/env bash
set -euo pipefail
umask 077
sdk="$ANDROID_HOME/build-tools/35.0.0"
jar="$ANDROID_HOME/platforms/android-35/android.jar"
root="$(pwd)"
out="$root/build/native-preview"
work="$(mktemp -d "$RUNNER_TEMP/cv-native.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$out" "$work/dex" "$work/lib/arm64-v8a"
bash native_engine/tools/stage_android_library.sh \
    "$ANDROID_HOME/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-objcopy" \
    build/native-android/libcv_native.so "$work/lib/arm64-v8a/libcv_native.so"
mapfile -t classes < <(find build/native-android/classes -name '*.class')
(( ${#classes[@]} > 0 ))
"$sdk/d8" --release --min-api 24 --lib "$jar" --output "$work/dex" "${classes[@]}"
"$sdk/aapt2" link -I "$jar" --manifest native_engine/android/AndroidManifest.xml -o "$work/unsigned.apk"
(cd "$work/dex" && zip -q "$work/unsigned.apk" classes.dex)
bash native_engine/tools/stage_android_notices.sh "$work/assets/licenses"
printf 'source=%s ci_run=%s channel=native-preview native_build=Release dex=release\n' "${GITHUB_SHA:-unknown}" "${GITHUB_RUN_ID:-local}" > "$work/assets/build-info.txt"
(cd "$work" && zip -q "$work/unsigned.apk" assets/licenses/OpenSSL.txt assets/licenses/NDK-toolchain.txt assets/licenses/NDK.txt assets/licenses/components.properties assets/build-info.txt)
(cd "$work" && zip -q "$work/unsigned.apk" lib/arm64-v8a/libcv_native.so)
"$sdk/zipalign" -P 16 -f 4 "$work/unsigned.apk" "$work/aligned.apk"
for name in KEYSTORE_BASE64 KEYSTORE_PASSWORD KEY_ALIAS KEY_PASSWORD; do
    if [[ -z "${!name:-}" ]]; then echo "::error::Missing signing secret: $name"; exit 1; fi
done
printf '%s' "$KEYSTORE_BASE64" | base64 --decode > "$work/release.keystore"
unset KEYSTORE_BASE64
keytool -exportcert -keystore "$work/release.keystore" -storepass:env KEYSTORE_PASSWORD -alias "$KEY_ALIAS" > "$work/cert.der"
expected="$(sha256sum "$work/cert.der" | cut -d' ' -f1)"
"$sdk/apksigner" sign --ks "$work/release.keystore" --ks-key-alias "$KEY_ALIAS" --ks-pass env:KEYSTORE_PASSWORD --key-pass env:KEY_PASSWORD --out "$out/CraftyVehicles-native-preview.apk" "$work/aligned.apk"
unset KEYSTORE_PASSWORD KEY_PASSWORD KEY_ALIAS
"$sdk/zipalign" -c -P 16 4 "$out/CraftyVehicles-native-preview.apk"
"$sdk/apksigner" verify --verbose --print-certs "$out/CraftyVehicles-native-preview.apk" > "$work/verify.txt"
actual="$(sed -n 's/^Signer #1 certificate SHA-256 digest: //p' "$work/verify.txt" | tr '[:upper:]' '[:lower:]')"
[[ "$expected" == "$actual" && "$(grep -c 'certificate SHA-256 digest:' "$work/verify.txt")" == 1 ]]
"$sdk/aapt" dump badging "$out/CraftyVehicles-native-preview.apk" > "$out/badging.txt"
grep -E "^package: name='com\.dpsmpx\.craftyvehicles\.nativepreview' versionCode='9' versionName='0\.1\.8-native-preview\.7'" "$out/badging.txt"
grep -Fx "native-code: 'arm64-v8a'" "$out/badging.txt"
if grep -q "^application-debuggable" "$out/badging.txt"; then echo "::error::Preview must not be debuggable"; exit 1; fi
unzip -p "$out/CraftyVehicles-native-preview.apk" assets/build-info.txt | cmp - "$work/assets/build-info.txt"
for asset in OpenSSL.txt NDK-toolchain.txt NDK.txt components.properties; do
    unzip -p "$out/CraftyVehicles-native-preview.apk" "assets/licenses/$asset" | cmp - "$work/assets/licenses/$asset"
done
printf 'Certificate SHA-256: %s\n' "$actual" > "$out/signing-certificate.txt"
(cd "$out" && sha256sum CraftyVehicles-native-preview.apk > SHA256SUMS.txt)
echo "Standalone native preview signed and verified."
