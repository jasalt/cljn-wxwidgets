#!/usr/bin/env bash
# Run a Bash script from stdin in the Windows VM's MSYS2 checkout.
set -euo pipefail
exec ssh -T -o BatchMode=yes -p 2222 Docker@host.lima.internal \
  'C:\msys64\usr\bin\env HOME=/home/Docker MSYSTEM=CLANG64 CHERE_INVOKING=1 C:\msys64\usr\bin\bash -lc "cd ~/cljn-wxwidgets && exec bash -se"'
