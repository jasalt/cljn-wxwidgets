Recommendation: build in a Windows 11 x86_64 VM on the Fedora machine, using the MSYS2 CLANG64 toolchain. Later, add a
GitHub Actions Windows job for CI.

Why MSYS2 CLANG64: ClojureNative already builds and tests on Windows this way. Its Windows CI workflow
(.github/workflows/build-win-compiler+runtime.yml) uses MSYS2 CLANG64 on windows-2022. It builds its own Clang with
bin/build-clang-msys2, installs its other dependencies as MSYS2 packages, and runs the full check. Recent commits
include "Fix Windows CI" and "Fix finding libraries in Windows". Following the path the compiler already tests avoids
most toolchain problems. MSYS2 also packages wxWidgets 3.2 for that environment, I believe as
mingw-w64-clang-x86_64-wxwidgets3.2-msw; I haven't checked the exact name. It comes with a wx-config that works like the
Linux and macOS ones.

Why a VM on Fedora rather than other routes:
- On the Mac: an M1 Mac runs Windows on ARM. ClojureNative's Windows CI only covers x86_64, and building LLVM under x86
  emulation would be very slow.
- Cross-compiling from Linux: jank compiles code while the program runs, so the compiler itself must run on Windows.
  Cross-compiling doesn't fit that.
- Wine: wxMSW apps mostly run under Wine, but I wouldn't expect ClojureNative's runtime compiler to work there. Bugs
  would be hard to tell apart from real Windows bugs.
- Nix: Nix doesn't run on Windows, so the flake setup can't be reused. MSYS2's package manager takes its place.

Steps:
1. VM: on Fedora, run Windows 11 in GNOME Boxes or virt-manager (KVM). Give it at least 8 cores and 16 GB of RAM,
   because building LLVM is the slow part.
2. Toolchain: install MSYS2 and open a CLANG64 shell. Build ClojureNative from the llm-wxwidgets-macos branch the way
   the CI workflow does. Expect hours for the first LLVM build, then keep the result. Install the wx package.
3. Scripts: the main changes in this repo are in the scripts. Nothing yet sets JANK and WX_CONFIG without Nix, and
   scripts/headless.sh needs a Windows case (MSYS2 reports uname -s as MINGW64*). Windows also has no virtual display
   like Xvfb, so tests would run on the desktop, as on macOS.
4. Library code: native.hpp uses only portable wx and standard C++, and the macOS work already removed the glibc-only
   ulong. I'd expect few code changes. Likely trouble spots are how wx-config's linker flags translate on Windows, the
   .exe suffix on build outputs, and how the program starts (console versus GUI program, and DPI handling).
5. CI: once it works in the VM, add a GitHub Actions job based on ClojureNative's Windows workflow, caching the LLVM
   build. GitHub's Windows runners provide a desktop session, so GUI tests usually work there. I'd expect that to make
   focus and typing checks easier than on macOS, but it's untested.

What to try first: a few hours spent getting ./run smoke to build and pass in the VM. That shows whether ClojureNative's
Windows build can compile and link wx. After that, the rest of the suite should mostly be script fixes, as it was for
macOS.

If you want, I'll open a beads issue for Windows support with these steps.
