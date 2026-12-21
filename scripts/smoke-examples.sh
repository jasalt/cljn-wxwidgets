#!/usr/bin/env bash
# AOT-build every runnable example and check that each opens a window and
# exits cleanly under Xvfb, or on the desktop on macOS (CLJN_WX_SMOKE=1 quits
# after the first idle).
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/headless.sh
export CLJN_WX_SMOKE=1
examples=(hello counter temperature flight timer crud circles cells mounted-counter mounted-temperature mounted-flight mounted-timer mounted-crud mounted-circles mounted-cells)
for name in "${@:-${examples[@]}}"; do
  ./run "$name" --build-only
  output=$(headless "target/$name" 2>&1) || {
    echo "example $name failed: $output" >&2
    exit 1
  }
  grep -Eq '^smoke: shown windows [1-9]' <<< "$output" || {
    echo "example $name showed no window: $output" >&2
    exit 1
  }
  echo "ok: example $name"
done
