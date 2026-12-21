# Windows

Plan: build and test in a Windows 11 x86_64 VM that runs on the Fedora host, using the MSYS2 CLANG64 toolchain. Add a
GitHub Actions Windows job for CI later.

## Why this setup

- **MSYS2 CLANG64:** ClojureNative already builds and tests on Windows this way. Its Windows CI workflow
  (`.github/workflows/build-win-compiler+runtime.yml`) uses MSYS2 CLANG64 on windows-2022 and builds its own Clang with
  `bin/build-clang-msys2`. Its other dependencies come from MSYS2 packages. MSYS2 also packages wxWidgets 3.2, which
  comes with a `wx-config`.
- **VM on the Fedora host, not inside Lima:** the Lima VM has 8 cores and 7 GB of RAM. That isn't enough for the LLVM
  build, and running a VM inside another VM would make that build slower still. The Windows VM runs on the host, and
  Lima reaches it over SSH at `host.lima.internal`.
- **dockur/windows:** a single container installs Windows unattended. It provides a web console and RDP, and uses KVM
  for speed. There's no ISO to download and no virt-manager setup.
- **Options ruled out:**
  - The M1 Mac runs Windows on ARM. ClojureNative's Windows CI only covers x86_64.
  - Cross-compiling from Linux doesn't fit. jank compiles code while the program runs, so the compiler itself must run
    on Windows.
  - Under Wine, ClojureNative's runtime compiler would probably not work, and bugs would be hard to tell apart from real
    Windows bugs.
  - Nix doesn't run on Windows. MSYS2's `pacman` takes its place.

## 1. VM (on the Fedora host)

```bash
mkdir -p ~/vms/win11
podman run -d --name win11 \
  --device /dev/kvm --device /dev/net/tun --cap-add NET_ADMIN \
  -e VERSION=11 -e CPU_CORES=8 -e RAM_SIZE=16G -e DISK_SIZE=128G \
  -e USER_PORTS="22" \
  -p 8006:8006 -p 3389:3389 -p 2222:22 \
  -v ~/vms/win11:/storage:Z \
  --stop-timeout 120 \
  docker.io/dockurr/windows
```

- With user-mode networking (`passt`), `-p 2222:22` forwards SSH to the container and `USER_PORTS=22` forwards it
  to Windows. Without the second hop, SSH resets before authentication.
- Watch the install at http://localhost:8006, or connect with RDP on `localhost:3389`.
- `:Z` relabels `~/vms/win11` as `container_file_t`. Without it, SELinux denies the container write access to
  `user_home_t`. Don't use `audit2allow`, and only use `:Z` on a folder dedicated to this VM.
- Stop the VM with `podman stop win11` and start it again with `podman start win11`. The disk image is kept in
  `~/vms/win11`.

## 2. Windows setup (one time)

In PowerShell, running as admin, enable SSH and install MSYS2:

```powershell
Add-WindowsCapability -Online -Name OpenSSH.Server~~~~0.0.1.0  # takes 15 minutes
Start-Service sshd; Set-Service sshd -StartupType Automatic
winget install MSYS2.MSYS2
```

### Authorize Lima's SSH key

In **Lima**, print the public key and its fingerprint. Copy only the complete `ssh-ed25519 ...` line.

```bash
cat ~/.ssh/id_ed25519.pub
ssh-keygen -lf ~/.ssh/id_ed25519.pub
```

In **Windows Administrator PowerShell** (not MSYS2), paste that line at the prompt. The default `Docker` account
uses the shared administrators key file. Write ASCII directly to avoid Notepad adding `.txt` or changing the encoding.
On an existing VM, use `Add-Content` instead of `Set-Content` to preserve other authorized keys.

```powershell
$keyfile = "$env:ProgramData\ssh\administrators_authorized_keys"
$key = Read-Host 'Paste the Lima public key'
Set-Content -Path $keyfile -Value $key -Encoding ascii
icacls.exe $keyfile /inheritance:r
icacls.exe $keyfile /grant:r "*S-1-5-32-544:F" "*S-1-5-18:F"
ssh-keygen -lf $keyfile
ssh-keygen -lf "$env:ProgramData\ssh\ssh_host_ed25519_key.pub"
```

The first fingerprint should match Lima's key. The second identifies the Windows host. Back in **Lima**, verify
that host fingerprint before accepting it on the first connection. The second command should print the Windows
account without prompting for a password.

```bash
ssh -p 2222 Docker@host.lima.internal whoami
ssh -o BatchMode=yes -o IdentitiesOnly=yes -i ~/.ssh/id_ed25519 -p 2222 Docker@host.lima.internal whoami
```

### Install dependencies and clone the repositories

In an MSYS2 CLANG64 shell, install the same packages as ClojureNative's Windows CI, plus wx:

```bash
pacman -Syu --noconfirm
pacman -S --noconfirm base-devel git unzip curl zip \
  mingw-w64-clang-x86_64-{ccache,git-lfs,cmake,libffi,doctest,libzip,gc,boost,go,libc++}
pacman -S --needed mingw-w64-clang-x86_64-wxwidgets3.2-msw
```

In the same MSYS2 CLANG64 shell, clone both repos into the VM's MSYS2 home folder (`C:\msys64\home\<user>`):

```bash
cd ~
git lfs install
git clone --recurse-submodules https://github.com/clojurenative/clojurenative.git
git clone https://github.com/jasalt/cljn-wxwidgets.git
```

Avoid shared folders: they're slow and break symlinks and case-sensitive paths. Move changes with `git push` and `git pull`.

## 3. Build ClojureNative

In the same MSYS2 CLANG64 shell, build ClojureNative's pinned LLVM/Clang packages. Keep the terminal open
and the VM running through both compilation and packaging.

```bash
cd ~/clojurenative/compiler+runtime
set -o pipefail
time ./bin/build-clang-msys2 2>&1 | tee ~/build-clang.log
```

You don't need to install `clang++` separately. On ClojureNative `5756c34b4`, `makepkg-mingw` installed MSYS2
Clang 23.1.8 to compile the pinned LLVM revision `106644f6c`. Seeing `clang++` on `PATH` at this point only
confirms the bootstrap compiler is available.

On the 8-core VM, Ninja finished all 7,204 steps about 43 minutes after the script started. `makepkg` then staged
files under `build/llvm-build/pkg/`. Those `Installing:` lines are **not** a system install. Wait for
`Clang/LLVM successfully compiled on MSYS2` before installing the packages from `build/llvm-install/`:

```bash
./bin/build-clang-msys2 -i
clang++ --version
llvm-config --version
```

Packaging finished after 49 minutes in total. `pacman` reported downgrades when replacing the newer MSYS2
packages. This is expected: both commands above reported `23.0.0git`, and `clang++` identified the
`jank-lang/llvm-project` revision `106644f6c`.

Build ClojureNative in the same directory. The configuration below found Clang `23.0.0git` under
`C:/msys64/clang64`. Start with four parallel jobs on a 16 GB VM; reduce to two if memory runs low.

```bash
./bin/configure -GNinja -DCMAKE_BUILD_TYPE=Debug \
  -Djank_local_clang=on -Djank_test=on -Djank_unity_build=on -Djank_force_phase_2=on \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
./bin/compile --parallel 4 2>&1 | tee ~/build-jank.log
test -x ./build/jank.exe
```

Verified all 253 build steps on Windows with four jobs. This revision prints help but exits 1 for `--help`;
use the smoke test below to verify the compiler.

### Optional Btrfs checkpoint

On the Fedora host, copy the `/storage` bind mount to a **new** directory on the same Btrfs filesystem.
Stop the VM first. The copy shares disk blocks until either copy changes; it won't protect against disk failure.

```bash
podman stop win11
cp -a --reflink=always ~/vms/win11 ~/vms/win11-llvm-built
podman start win11
```

## 4. Running from Lima

From the repo root in Lima, pipe Bash commands to `scripts/win.sh`. It runs them in the **Windows checkout**,
not the Lima working tree. Windows SSH defaults to `C:\Users\Docker`, so the wrapper explicitly sets
`HOME=/home/Docker` before starting MSYS2 CLANG64.

```bash
scripts/win.sh <<'EOF'
pwd
echo "$MSYSTEM"
wx-config --version
EOF
```

Verified output: `/home/Docker/cljn-wxwidgets`, `CLANG64`, `3.2.11`. To check the LLVM build from another shell:

```bash
echo 'tail -20 ~/build-clang.log' | scripts/win.sh
```

SSH sessions have no interactive desktop. Run GUI tests that need focus or typing via RDP or the web console.

## 5. Build the smoke test

In CLANG64, `scripts/wx-flags.sh` defaults to `~/clojurenative/compiler+runtime/build/jank.exe` and `wx-config`
from `PATH`. Override `JANK` or `WX_CONFIG` for other installations. Verified the generated flags in MSYS2,
including the Windows module path `src;examples;examples/7guis;test`.

After building ClojureNative, run from Lima with the updated scripts in the Windows checkout:

```bash
echo './run smoke' | scripts/win.sh
```

Verified from a clean build: `ok: smoke`. This UTF-8 round trip doesn't open a window. The PE/COFF warning about
`-rpath` is harmless. Keep `/clang64/bin` on `PATH` when running the executable so Windows can find the DLLs.

`wx-config` specifies `WXUSINGDLL`, but jank resolves the usual wx library names to static `.a` files.
That causes undefined `__declspec(dllimport)` symbols. The CLANG64 flags use the MSYS2 wxWidgets 3.2 DLL
basenames in `bin` instead, so both jank's JIT and the linker can load them.

To build the first GUI example without opening a window:

```bash
echo './run hello --build-only' | scripts/win.sh
```

Verified that `target/hello.exe` links both the MSW core and base DLLs. Windows jank rejected direct
`wxWindow*` downcasts in widget property access, so the typed accessors in `native.hpp` handle them.
To check the window, run `./target/hello.exe` in the desktop CLANG64 shell from `~/cljn-wxwidgets`.

### 7GUIs manual testing

All 14 examples compiled on Windows and import the wxMSW core DLL. To rebuild both variants from Lima:

```bash
scripts/win.sh <<'EOF'
for app in {,mounted-}{counter,temperature,flight,timer,crud,circles,cells}; do
  ./run "$app" --build-only
done
EOF
```

In the Windows desktop's **MSYS2 CLANG64** shell, launch each example in turn. Close each window to advance
from the seven handle-based examples to the seven mounted examples. Compilation alone doesn't verify GUI behavior.

```bash
cd ~/cljn-wxwidgets
for app in {,mounted-}{counter,temperature,flight,timer,crud,circles,cells}; do
  echo "$app"
  "./target/$app.exe"
done
```

### Remaining checks

- **Scripts:** `scripts/headless.sh` needs a Windows case, because MSYS2 reports `uname -s` as `MINGW64*`. Windows has no virtual
  display like Xvfb, so tests run on the desktop, as on macOS.
- **GUI:** Verify startup and DPI handling on the Windows desktop.

## 6. CI

Once it works in the VM, add a GitHub Actions job based on ClojureNative's Windows workflow, caching the LLVM build.
GitHub's Windows runners provide a desktop session, so GUI tests usually work there. That's untested.
