#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if (( $# > 2 )); then
  echo "Usage: $0 [cljn-logo.png] [output.png]" >&2
  exit 2
fi
input=${1:-"$root/tmp/cljn-logo-transparent.png"}
output=${2:-"$root/tmp/cljn-wxwidgets.png"}
magick=${MAGICK:-magick}

command -v "$magick" >/dev/null || { echo 'ImageMagick 7 (magick) is required.' >&2; exit 1; }
[[ -f "$input" ]] || { printf 'Missing input PNG: %s\n' "$input" >&2; exit 1; }
if [[ "$input" -ef "$output" || "$root/assets/WxWidgets.svg" -ef "$output" ]]; then
  echo 'Output must not overwrite an input logo.' >&2
  exit 2
fi

# 80% of 512, rounded to the nearest pixel. Keep both aspect ratios.
mkdir -p -- "$(dirname -- "$output")"
"$magick" -size 512x512 xc:none \
  \( "$input" -resize 410x410 +repage \) -gravity northwest -compose over -composite \
  \( -background none "$root/assets/WxWidgets.svg" -resize 410x410 +repage \) \
  -gravity southeast -compose over -composite "PNG32:$output"
printf 'Wrote %s\n' "$output"
