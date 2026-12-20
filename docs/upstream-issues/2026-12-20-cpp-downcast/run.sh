#!/usr/bin/env bash
# Env: JANK (ClojureNative binary), WX (wxWidgets prefix sharing JANK's glibc).
set -euo pipefail
cd "$(dirname "$0")"
WX=${WX:?set WX to a wxWidgets 3.2 prefix, e.g. nixpkgs wxwidgets_3_2}
exec xvfb-run -a "${JANK:-jank}" \
  -I "$WX/lib/wx/include/gtk3-unicode-3.2" -I "$WX/include/wx-3.2" \
  -D WXUSINGDLL -D __WXGTK__ -L "$WX/lib" -lwx_gtk3u_core-3.2 -lwx_baseu-3.2 \
  --module-path . run current.jank
