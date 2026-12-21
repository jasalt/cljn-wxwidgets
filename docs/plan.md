# Development plan

How to build what the [README](../README.md) describes. Decisions are listed first, then phases. Each decision is the simplest option that the 7GUIs tasks need; reconsider one only when a task shows it is insufficient.

## Decisions

### Constructors are vars with a stable type

Each widget constructor is a function var created by one macro, for example `(defwidget TextCtrl …)`. The macro registers the function in a table mapping it to a type keyword (`:TextCtrl`). Redefining the constructor, such as when reloading the namespace, replaces its entry. The renderer compares types by keyword, never by function identity, so a reload does not recreate the window tree.

Evaluating a view vector such as `[wx/Button opts]` only refers to the function. No widget is created until the renderer calls it.

### Layouts are data

`wx/HBox` and `wx/VBox` return vectors, identical to the view syntax:

```clojure
(defn HBox [opts & children] (into [HBox opts] children))
```

`(wx/layout! window layout)` builds a fresh sizer tree from that data for the window's existing child handles and calls `Layout()`. The mounted renderer uses the same function. Sizers have no handles and are never diffed: when a container's children or layout options change, its whole sizer tree is rebuilt. Rebuilding sizers is cheap, and it keeps windows and their state.

### Native boundary: one small C++ header

Settled by the [native-boundary spike](research/spikes/2026-12-20-native-boundary/README.md). One header, `src/cljn_wxwidgets/native.hpp`, contains only:

- app startup (explicit `wxApp` instance), loop, quit and main-thread calls
- the handle table, `id → wxWeakRef<wxWindow>`
- constructors for objects that wx deletes. Use ordinary C++ `new` in the header, never `cpp/new`: the latter uses GC storage, and `Destroy()` on such a window aborts with `free(): invalid size`.
- event binding and copying event fields to plain data
- `wxString` and value conversions

Use `cpp/cast` in ClojureNative, not per-widget C++ helpers. The [pinned fork](upstream-issues/2026-12-20-cpp-downcast/README.md) supports `static_cast` semantics. Before `(cpp/cast (:* cpp/wxTextCtrl) w)`, check that the handle is live and its registered type matches: this cast adjusts the pointer but does not check the runtime type. Never round-trip through `void*`; that loses the adjustment for secondary bases such as `wxTextEntry`. Require the fork until an upstream build passes `docs/upstream-issues/2026-12-20-cpp-downcast/run.sh fixed`.

Everything else is ClojureNative: handler and state tables, option handling, layout, reconciliation and the public API. Property setters may call wx directly through `cpp/` on a downcast pointer. The C++ stays in the header rather than in `cpp/raw` forms, so the build's header-change check sees it. Budget: a few hundred lines; growth beyond that is a signal to revisit the design.

### Handles and lifetime

The handle table stores `wxWeakRef`, so destroyed windows read as dead without destroy-event bookkeeping. `wx/destroy!` calls `Destroy()`. Children die immediately. wx deletes top-level windows when the event loop idles, so their handles stay alive until then. Operations on a dead handle throw. ClojureNative-side tables (handlers, renderer state) are cleaned up from `wxEVT_DESTROY` and by checking liveness; the native table itself needs no cleanup.

### Event bridge

Native code never holds a ClojureNative function, because the ClojureNative garbage collector cannot see C++ captures. Each `Bind` lambda captures only the handle and event type, and calls one ClojureNative dispatch function. Handlers live in a ClojureNative atom, `{[id event] f}`.

The native event is bound once per `(handle, event)`, on first use. `wx/on!` and re-renders only replace the function in the atom, so new inline `(fn …)` values on every render cost nothing native. `wx/off!` removes the entry, and the binding stays as a no-op.

The dispatcher copies the event fields it needs into a map before calling the handler. Exceptions are caught at the boundary and reported, never propagated into wx. After the handler, low-level events (mouse, key, paint helpers, close) call `Skip()` so native behavior continues; `wx/veto!`, valid only during the handler, prevents that. Command events such as `:click` do not propagate to parents.

### Threading and lifecycle

wxGTK needs its loop on the main thread. Use only the `run!` model: the main thread creates the app, runs setup and then the loop. nREPL and other threads send work to it with `CallAfter` and wait for the result with a deadline. Calls already on the main thread run directly. There is no `start!` on a background thread and no restart within a process. During development, closing the last window does not quit (`SetExitOnFrameDelete(false)`).

### Painting and grids without subclasses

Circle Drawer paints on a plain `wx/Panel`: `:paint` and mouse events are bound like any other event, and the paint handler draws through a buffered paint DC that exists only for the handler call. Cells uses a plain `wxGrid` filled with `SetCellValue`, rewriting only changed cells. 26×100 cells is small enough. A virtual table would need a C++ subclass calling into ClojureNative; it is needed only for a pull-based Cells variant, which is outside the first scope. The planned scope therefore has no custom C++ classes.

### Testing

On Linux, run tests under `xvfb-run` with the X11 GTK backend. macOS has no virtual display, so tests run on the desktop ([`scripts/headless.sh`](../scripts/headless.sh); see the [macOS results](research/macos-2026-12-21.md)). Most tests build real widgets, send native events through `ProcessWindowEvent` (as the spike does), and check state and widget values. Keep a few real-input tests with `wxUIActionSimulator` for focus, caret and keyboard behavior that synthetic events cannot show.

### Tooling

Same layout and commands as `cljn-qt`: `src/`, `test/`, `examples/`, `./dev` (JIT with nREPL), `./run` (AOT binary), `./run-tests`, Nix flake and devenv, ClojureNative from a sibling checkout, MIT license, beads for tasks.

ClojureNative and wx come from one Nix flake ([`flake.nix`](../flake.nix)): `jank.url = "git+file:../clojurenative-wxwidgets?submodules=1"`, and `nixpkgs.follows = "jank/nixpkgs"`, so wx (`wxwidgets_3_2`) and `pkg-config` always come from **the nixpkgs revision locked in the ClojureNative checkout's `flake.lock`**. ClojureNative and wx then share one glibc, so the JIT loads wx without patching. Verified 2026-12-20: the spike passes with ClojureNative and wx 3.2.11 from nixpkgs `02f5696b` (glibc 2.42), and with ClojureNative and wx 3.2.12 from `1e69be93` (glibc 2.44). Mixing revisions fails: ClojureNative on glibc 2.42 cannot load wx built against 2.44.

`../clojurenative-wxwidgets` is a git worktree of `../clojurenative` on branch `llm-wxwidgets-macos`: `origin/main` plus the fixes this library needs. These are the [`cpp/cast` downcast](upstream-issues/2026-12-20-cpp-downcast/README.md) (branch `llm-wxwidgets-support`), and the macOS fixes from `llm-macos-fixes` (nixpkgs `1e69be93`, AOT framework linking, GC registration of `future` threads). The URL has no ref, so Nix builds whatever is committed there; uncommitted changes are ignored. After committing on the branch, `nix flake update jank` picks the change up. Nix fetches submodules recursively, so the worktree needs them all, including immer's nested ones (`git submodule update --init --recursive`). Building the package also runs ClojureNative's test suite and takes roughly half an hour on 8 cores. For quicker iteration on ClojureNative itself, use an incremental cmake build in the worktree inside its own `nix develop`.

With `follows` there is no second pin to update. When the ClojureNative `flake.lock` changes nixpkgs (an upstream bump, or switching branches), `nix flake update jank` moves wx along with it. A mismatch from any other setup shows up as `Symbols not found` or `GLIBC_x.y not found` when wx loads.

The host-wx route (Fedora `wxGTK-devel` with a ClojureNative binary patched to the host loader, as `cljn-qt/build.sh` does for Qt) also works, but only as a fallback without Nix. It is not reproducible and is not the route for testing ClojureNative changes. The stale `cmake` build in `../clojurenative/compiler+runtime/build` crashed on `(println "hi")` even inside `nix develop` on 2026-12-20; ignore it. A fresh cmake build in `../clojurenative-wxwidgets` works.

### Runtime notes

`(deref p ms timeout-val)` returns `nil` instead of the value or `timeout-val` in this ClojureNative build, for both promises and futures (checked over nREPL 2026-12-20; local draft [`upstream-issues/2026-12-20-timed-deref`](upstream-issues/2026-12-20-timed-deref/README.md)). Use `cljnwx::wait_for` for bounded waits. `Thread/sleep` does not resolve; use `wxMilliSleep`.

## Phases

1. **Boundary and loop.** Write the flake described above. Create the repository skeleton and the native header from the spike. Make `run!` work in JIT with nREPL and as an AOT binary. Verify that REPL calls reach the main thread, windows close and reopen, quit ends the process, and tests run under Xvfb.
2. **Handles API and Counter.** Add `defwidget`, the type table, `get`, `set!`, `on!`, `off!`, `veto!`, `layout!`, `show!`, `destroy!`, `alive?` and inspection (`children`, `info`). Cover Frame, Panel, Button, StaticText and TextCtrl. Test dead handles, deferred top-level deletion, handler exceptions, handler replacement and namespace reload. Write `handles/counter`.
3. **Mounted API and editing.** Add `ui/mount!`, `ui/root`, `ui/unmount!`, coalesced atom watches, reuse by type and position or `:key`, minimal property writes and sizer rebuilds. Write Counter, Temperature Converter and Flight Booker in both styles. Check that there is no edit echo, partial input is kept, and unmount leaves no handlers or watches.
4. **Timer and CRUD.** Add Gauge, Slider, ListBox and Choice, timers owned by windows, and selection handling. Check reset ordering, selection identity and closing a window with queued work. Write both styles.
5. **Circle Drawer and Cells.** Add the paint event and drawing commands, mouse events, a dialog, undo, and the grid adapter. Write both styles and record results with the [comparison protocol](research/comparison.md). Done: [results](research/comparison-results-2026-12-20.md).
6. **macOS and research.** Run the suite on macOS and document differences ([results](research/macos-2026-12-21.md)). Focus and real input passed manual testing but failed in the automated background run. Then try an optional reactive layer outside the core: one-way derived values and shared editable bindings, compared against the atom-based versions on feedback, ordering and cleanup.
