#!/usr/bin/env bash
# Stage original upstream license files from the exact installed toolchain.
set -euo pipefail
out="${1:?license directory required}"
ndk="$ANDROID_HOME/ndk/27.2.12479018"
openssl=build/openssl-android
mkdir -p "$out"
install -m 644 "$openssl/LICENSE.txt" "$out/OpenSSL.txt"
install -m 644 "$ndk/NOTICE.toolchain" "$out/NDK-toolchain.txt"
install -m 644 "$ndk/NOTICE" "$out/NDK.txt"
version="$(sed -nE 's/^#[[:space:]]*define[[:space:]]+OPENSSL_VERSION_STR[[:space:]]+"([^"]+)".*/\1/p' "$openssl/include/openssl/opensslv.h")"
ndk_version="$(sed -nE 's/^Pkg.Revision[[:space:]]*=[[:space:]]*([^[:space:]]+).*/\1/p' "$ndk/source.properties")"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
[[ "$ndk_version" == 27.2.12479018 ]]
printf 'openssl=%s\nndk=%s\n' "$version" "$ndk_version" > "$out/components.properties"
# Check that the source notices contain the runtime license sections,
# not just an arbitrary nonempty file. Preserve bytes without edits.
grep -Fq 'END OF TERMS AND CONDITIONS' "$out/OpenSSL.txt"
grep -Fq 'LLVM Exceptions' "$out/NDK-toolchain.txt"
grep -Fq 'The libc++abi library' "$out/NDK-toolchain.txt"
grep -Fq 'The compiler_rt library' "$out/NDK-toolchain.txt"
grep -Fq 'The Android Open Source Project' "$out/NDK.txt"
for asset in OpenSSL.txt NDK-toolchain.txt NDK.txt components.properties; do
    test -s "$out/$asset"
    test "$(stat -c %s "$out/$asset")" -le 8388608
done
