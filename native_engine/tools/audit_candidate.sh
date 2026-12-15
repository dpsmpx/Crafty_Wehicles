#!/usr/bin/env bash
# Inspect only public build outputs; do not access signing credentials.
set -euo pipefail
export LC_ALL=C
candidate="${1:?candidate directory required}"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
game="$candidate/CraftyVehicles-native-preview.apk"
server="$candidate/CraftyVehicles-native-server.apk"
linux="$candidate/CraftyVehicles-LAN-server-linux-x64"
windows="$candidate/CraftyVehicles-LAN-server-windows-x64.exe"

# The notices must actually be packaged in both signed APKs.
unzip -p "$game" assets/licenses/OpenSSL.txt > "$work/game-license.txt"
unzip -p "$server" assets/licenses/OpenSSL.txt > "$work/server-license.txt"
test -s "$work/game-license.txt"
cmp "$work/game-license.txt" "$work/server-license.txt"
for asset in NDK-toolchain.txt NDK.txt components.properties; do
    unzip -p "$game" "assets/licenses/$asset" > "$work/game-$asset"
    unzip -p "$server" "assets/licenses/$asset" > "$work/server-$asset"
    test -s "$work/game-$asset"
    cmp "$work/game-$asset" "$work/server-$asset"
done
grep -E '^openssl=[0-9]+\.[0-9]+\.[0-9]+
test -s "$candidate/OpenSSL-linux-notice.txt"
test -s "$candidate/OpenSSL-windows-notice.txt"
unzip -p "$game" lib/arm64-v8a/libcv_native.so > "$work/libcv_native.so"
unzip -p "$server" lib/arm64-v8a/libcv_server.so > "$work/libcv_server.so"

{
    printf 'Candidate binary audit\nSource: %s\nCI: %s\n' "${GITHUB_SHA:-unknown}" "${GITHUB_RUN_ID:-local}"
    printf '\nRaw distribution sizes (bytes, not Actions ZIP):\n'
    for path in "$game" "$server" "$linux" "$windows"; do
        printf '%s %s\n' "$(stat -c %s "$path")" "$(basename "$path")"
    done
    printf '\nUncompressed Android native libraries (bytes):\n'
    for path in "$work/libcv_native.so" "$work/libcv_server.so"; do
        printf '%s %s\n' "$(stat -c %s "$path")" "$(basename "$path")"
    done
    printf '\nELF dynamic sections (DT_NEEDED lists runtime imports):\n'
    for path in "$linux" "$work/libcv_native.so" "$work/libcv_server.so"; do
        printf '\n--- %s ---\n' "$(basename "$path")"
        readelf -d "$path"
    done
    printf '\nWindows PE imported DLLs:\n'
    objdump -p "$windows" > "$work/pe.txt"
    grep 'DLL Name:' "$work/pe.txt"
    printf '\nOpenSSL notice SHA-256 (both Android notices identical):\n'
    printf '%s Android OpenSSL.txt\n' "$(sha256sum "$work/game-license.txt" | cut -d ' ' -f1)"
    (cd "$candidate" && sha256sum OpenSSL-linux-notice.txt OpenSSL-windows-notice.txt)
    printf '\nAndroid NDK notices and component metadata (both APKs identical):\n'
    for asset in NDK-toolchain.txt NDK.txt components.properties; do
        printf '%s %s\n' "$(sha256sum "$work/game-$asset" | cut -d ' ' -f1)" "$asset"
    done
    cat "$work/game-components.properties"
    printf '\nScope: declared build dependencies and observed dynamic imports; not a complete SBOM or asset license audit.\n'
} > "$candidate/BINARY-AUDIT.txt"
test -s "$candidate/BINARY-AUDIT.txt"
# Print the measured values and imports in CI, avoiding a download just to read them.
sed -n '/^Raw distribution sizes/,/^ELF dynamic sections/p' "$candidate/BINARY-AUDIT.txt"
grep -E '^(--- |.*\(NEEDED\)|[[:space:]]*DLL Name:)' "$candidate/BINARY-AUDIT.txt"
# All four distributions intentionally link OpenSSL statically.
if grep -Ei '\(NEEDED\).*\[(libssl|libcrypto)[^]]*\]|DLL Name:[[:space:]]*(libssl|libcrypto)' "$candidate/BINARY-AUDIT.txt"; then
    echo 'Unexpected dynamic OpenSSL dependency' >&2; exit 1
fi
 "$work/game-components.properties"
grep -Fx 'ndk=27.2.12479018' "$work/game-components.properties"
test -s "$candidate/OpenSSL-linux-notice.txt"
test -s "$candidate/OpenSSL-windows-notice.txt"
unzip -p "$game" lib/arm64-v8a/libcv_native.so > "$work/libcv_native.so"
unzip -p "$server" lib/arm64-v8a/libcv_server.so > "$work/libcv_server.so"

{
    printf 'Candidate binary audit\nSource: %s\nCI: %s\n' "${GITHUB_SHA:-unknown}" "${GITHUB_RUN_ID:-local}"
    printf '\nRaw distribution sizes (bytes, not Actions ZIP):\n'
    for path in "$game" "$server" "$linux" "$windows"; do
        printf '%s %s\n' "$(stat -c %s "$path")" "$(basename "$path")"
    done
    printf '\nUncompressed Android native libraries (bytes):\n'
    for path in "$work/libcv_native.so" "$work/libcv_server.so"; do
        printf '%s %s\n' "$(stat -c %s "$path")" "$(basename "$path")"
    done
    printf '\nELF dynamic sections (DT_NEEDED lists runtime imports):\n'
    for path in "$linux" "$work/libcv_native.so" "$work/libcv_server.so"; do
        printf '\n--- %s ---\n' "$(basename "$path")"
        readelf -d "$path"
    done
    printf '\nWindows PE imported DLLs:\n'
    objdump -p "$windows" > "$work/pe.txt"
    grep 'DLL Name:' "$work/pe.txt"
    printf '\nOpenSSL notice SHA-256 (both Android notices identical):\n'
    printf '%s Android OpenSSL.txt\n' "$(sha256sum "$work/game-license.txt" | cut -d ' ' -f1)"
    (cd "$candidate" && sha256sum OpenSSL-linux-notice.txt OpenSSL-windows-notice.txt)
    printf '\nScope: declared build dependencies and observed dynamic imports; not a complete SBOM or asset license audit.\n'
} > "$candidate/BINARY-AUDIT.txt"
test -s "$candidate/BINARY-AUDIT.txt"
# Print the measured values and imports in CI, avoiding a download just to read them.
sed -n '/^Raw distribution sizes/,/^ELF dynamic sections/p' "$candidate/BINARY-AUDIT.txt"
grep -E '^(--- |.*\(NEEDED\)|[[:space:]]*DLL Name:)' "$candidate/BINARY-AUDIT.txt"
# All four distributions intentionally link OpenSSL statically.
if grep -Ei '\(NEEDED\).*\[(libssl|libcrypto)[^]]*\]|DLL Name:[[:space:]]*(libssl|libcrypto)' "$candidate/BINARY-AUDIT.txt"; then
    echo 'Unexpected dynamic OpenSSL dependency' >&2; exit 1
fi
