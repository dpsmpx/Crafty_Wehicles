#!/usr/bin/env bash
set -euo pipefail
version=3.5.9
sha=603f5602e2eef00d77fbd429d34dcd5822bb301757a1bc9cdb24c670f1eb859a
prefix="$PWD/build/openssl-android"
export ANDROID_NDK_ROOT="$ANDROID_HOME/ndk/27.2.12479018"
export PATH="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH"
work="$(mktemp -d "$RUNNER_TEMP/cv-openssl.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
curl --fail --location --retry 3 "https://github.com/openssl/openssl/releases/download/openssl-$version/openssl-$version.tar.gz" -o "$work/source.tar.gz"
echo "$sha  $work/source.tar.gz" | sha256sum --strict -c -
tar -xzf "$work/source.tar.gz" -C "$work"
cd "$work/openssl-$version"
./Configure android-arm64 -D__ANDROID_API__=24 --prefix="$prefix" --libdir=lib no-shared no-tests no-module
make -j4 build_libs
make install_dev
cp LICENSE.txt "$prefix/LICENSE.txt"
test -s "$prefix/lib/libssl.a"
test -s "$prefix/lib/libcrypto.a"
