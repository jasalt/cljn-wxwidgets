#!/usr/bin/env bash
# Usage: ./run.sh [current|fixed]   (default: current)
# Run inside `nix develop` from the repository root, which provides JANK,
# WX_CONFIG and xvfb-run. current.jank shows the problem on any ClojureNative;
# fixed.jank needs branch llm-wxwidgets-support.
set -euo pipefail
cd "$(dirname "$0")"
name=${1:-current}
wx_config=${WX_CONFIG:-wx-config}
flags=()
for f in $("$wx_config" --cxxflags --libs core,base); do
  case $f in
    -pthread) ;;
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    *) flags+=("$f") ;;
  esac
done
exec xvfb-run -a "${JANK:-jank}" "${flags[@]}" --module-path . run "$name.jank"
