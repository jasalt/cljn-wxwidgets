#!/usr/bin/env bash
# Run the native-boundary spike under Xvfb. Run inside `nix develop` from the
# repository root, which provides JANK, WX_CONFIG and xvfb-run with
# ClojureNative and wx sharing one nixpkgs.
set -euo pipefail
cd "$(dirname "$0")"
JANK=${JANK:?run inside nix develop, or set JANK}
flags=()
for f in $("${WX_CONFIG:-wx-config}" --cxxflags --libs core,base); do
  case $f in
    -pthread) ;;
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    *) flags+=("$f") ;;
  esac
done
exec xvfb-run -a "$JANK" -I . "${flags[@]}" --module-path . run spike.jank
