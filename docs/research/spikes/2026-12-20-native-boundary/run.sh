#!/usr/bin/env bash
# Run the native-boundary spike against host (Fedora) wxGTK 3.2 under Xvfb.
# JANK must load host libraries; cljn-qt's build.sh makes such a patched copy
# of the Nix ClojureNative binary (target/jank-sys/bin/jank).
set -euo pipefail
cd "$(dirname "$0")"
JANK=${JANK:?set JANK to a ClojureNative binary that can load host libraries}
export JANK_EXTRA_FLAGS=" -Wl,--allow-shlib-undefined -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2"
flags=()
for f in $(wx-config --cxxflags --libs core,base); do
  case $f in
    -pthread) ;;
    -I*|-D*|-L*) flags+=("${f:0:2}" "${f:2}") ;;
    *) flags+=("$f") ;;
  esac
done
exec xvfb-run -a "$JANK" -I . "${flags[@]}" --module-path . run spike.jank
