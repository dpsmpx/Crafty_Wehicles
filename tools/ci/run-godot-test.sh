#!/usr/bin/env bash
set -euo pipefail
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
set +e
timeout --signal=TERM --kill-after=5s 120s godot --headless --path . "$@" 2>&1 | tee "$log"
rc=${PIPESTATUS[0]}
set -e
if grep -E 'SCRIPT ERROR|Parse Error|Failed to load script' "$log"; then
  echo "::error::Godot script error detected"
  exit 1
fi
if [[ "$rc" == 124 || "$rc" == 137 ]]; then
  echo "::error::Test exceeded 120-second limit"
fi
exit "$rc"
