# Sourced by run-tests and smoke-examples.sh: `headless cmd...` runs a GUI
# program under a timeout without needing a desktop where possible.
# Linux: Xvfb with the X11 GTK backend. macOS: wxOSX has no virtual display,
# so windows open on the real desktop (briefly) and the session must be
# logged in.
# Failed wx checks go to stderr rather than a modal alert that would hang.
export CLJN_WX_ASSERTS=stderr
case $(uname -s) in
  Darwin) headless() { timeout "${WX_TEST_TIMEOUT:-60}" "$@"; } ;;
  *)
    export GDK_BACKEND=x11
    headless() { timeout "${WX_TEST_TIMEOUT:-60}" xvfb-run -a "$@"; }
    ;;
esac
