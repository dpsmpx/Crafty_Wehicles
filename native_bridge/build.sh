#!/usr/bin/env bash
set -euo pipefail
root="$(pwd)"
mode="${1:?linux or android}"
case "$mode" in linux|android);; *) exit 2;; esac
revision=e83fd0904c13356ed1d4c3d09f8bb9132bdc6b77
work="$(mktemp -d "${RUNNER_TEMP:-/tmp}/cv-bridge.XXXXXXXX")"
trap 'rm -rf "$work"' EXIT
curl --fail --location --retry 3 "https://github.com/godotengine/godot-cpp/archive/$revision.tar.gz" -o "$work/cpp.tar.gz"
tar -xzf "$work/cpp.tar.gz" -C "$work"
source="$work/godot-cpp-$revision"
mkdir -p "$source/cvbridge" "$root/native_bridge/bin"
cp native_bridge/{SConstruct,bridge.cpp,profile.json,offscreen.cpp,offscreen.h,gpu_ring.h} native_probe/{live_pose.h,replay.h,motion.h,scene_packet.h,renderer.cpp,draw_order.h,frustum.h} "$source/cvbridge/"
args=(platform="$mode" target=template_release debug_symbols=no build_profile="$source/cvbridge/profile.json")
if [[ "$mode" == android ]]; then
  args+=(arch=arm64 ndk_version=27.2.12479018 android_api_level=24)
else
  args+=(arch=x86_64)
fi
scons -C "$source/cvbridge" -j2 "${args[@]}"
test -s "$source/cvbridge/bin/libcv_pose_bridge.so"
cp "$source/cvbridge/bin/libcv_pose_bridge.so" "$root/native_bridge/bin/libcv_pose_bridge.$mode.so"
cp "$source/LICENSE.md" "$root/native_bridge/bin/GODOT_CPP_LICENSE.md"
cp "$root/native_bridge/cv_pose_bridge.gdextension.in" "$root/native_bridge/cv_pose_bridge.gdextension"
