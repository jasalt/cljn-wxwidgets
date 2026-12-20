# 7GUIs comparison results: cljn-wxwidgets vs cljn-qt (2026-12-20)

This document applies the method in [comparison.md](comparison.md). All runs were on one host, with local checkouts only. Nothing was published.

## Environment

| Field | cljn-wxwidgets | cljn-qt |
|---|---|---|
| Revision | `master` at the commit that adds this file (parent `18a58d0`) | `02ea09f` (working tree: `examples/7guis/README.md` modified, not by this work) |
| ClojureNative | `/nix/store/3bgzjjcdmngqj5kmjx92yq9anrx112bh-jank-git` (fork `../clojurenative-wxwidgets` `a98db7e29`) | `/nix/store/4rqk5s7i0lblfabqd2za9hyzh55fs156-jank-git` |
| Toolkit | wxWidgets 3.2.11, GTK 3 port | Qt 6.12.1 |
| Display backend | Xvfb through `xvfb-run -a`, `GDK_BACKEND=x11` | `QT_QPA_PLATFORM=offscreen` |
| OS | Fedora 44, Linux 6.19.10-300.fc44.x86_64 (Lima VM) | same |
| Build flags | `wx-config --cxxflags --libs adv,core,base`, jank default `-O` | `build.sh` `OPT=2`; JIT runs via `examples/7guis/run` |

**Domain diff:** all eight files in `examples/7guis/domain/` are byte-identical (`cmp`): cells, cells_pull, circle_fragments, circles, crud, flight, temperature and timer.

The ClojureNative builds differ. cljn-wxwidgets needs its fork for `cpp/cast` downcasts. Timings therefore compare toolkits plus compiler builds, not toolkits alone.

## Matched cases

"pass" means a check drove that variant's widgets with synthetic events and passed in this run. Shared domain checks (`domain-check`, `cells-check`) are not counted as a GUI pass.

| Task | wx handles | wx mounted | Qt handles | Qt mounted | Qt check run |
|---|---|---|---|---|---|
| Counter | pass | pass | pass | pass | `checks.counter` |
| Temperature | pass | pass | pass | pass | `checks.temperature` |
| Flight Booker | pass | pass | pass | pass | `checks.flight` |
| Timer | pass | pass | pass | pass | `checks.timer` |
| CRUD | pass | pass | pass | pass | `checks.crud` |
| Circle Drawer | pass | pass | pass | **unavailable** | `checks.circles` |
| Cells | pass | pass | pass | **unavailable** | `checks.cells` |

**Correction (review):** the first version of this table marked the Qt columns from the routine set alone. That set only drives CRUD and Circle Drawer through widgets, so those Qt passes were not backed for the other tasks. The feature checks were then run one by one: `QT_QPA_PLATFORM=offscreen examples/7guis/run checks.<task>` for counter, temperature, flight, timer and cells. They printed "both approaches passed" for Counter and Temperature, "handles, mounted and bindings passed" for Flight Booker, "handles, mounted and timestamped passed" for Timer, and "breadth-first and dependency-ordered passed" for Cells (handles only).

The first version also marked mounted Circle Drawer as passing while its dialog was never shown. The scenario checked only that the dialog existed. Fixed in `0684868`, which added a native `IsShown` check.

- **wx evidence:** `./run-tests` gives 28 `ok` lines: the suites plus a smoke run of each example. The scenario assertions live in `test/cljn_wxwidgets/scenarios.jank` (both styles) and `test/cljn_wxwidgets/phase4.jank`.
- **Qt evidence:** the routine `examples/7guis/run checks` (domain, cells, CRUD in three implementations, circles handles and command replay), plus the five feature checks listed above.
- **Qt's third style:** Qt also has a `reactive/` style (Circle Drawer, Cells, CRUD, Flight, Timer). wx has no equivalent, so those rows are unmatched and are not compared.

### Per-task evidence

| Task | Evidence collected (wx) | Qt counterpart |
|---|---|---|
| Counter | One transition per click. A handler replaced through `on!` is the only one that runs. Window and count are retained (`scenarios`, `reload`). | `checks.counter` |
| Temperature | Active text and caret are kept through partial and mid-string edits. The peer value is converted. No edit echo (`scenarios`, `typing`). | `checks.temperature`, `domain-check` |
| Flight | Raw input is kept. Validation and enablement agree. One booking uses the clicked snapshot (`scenarios`). | `domain-check`, `checks.flight` |
| Timer | Elapsed time and gauge are checked at fixed timestamps from an injected clock. A duration change while running and a reset are checked against a domain oracle. Nothing ticks after close (`scenarios`, `phase4`, `timers`). | `domain-check`, `checks.timer` |
| CRUD | Selection is by record identity under filtering, external insert and delete. Editor contents and focus are checked (`scenarios`, `phase4`). | `checks.crud` |
| Circle Drawer | Hit target at an overlap (nearer circle). Live preview across 10 slider moves, checked on rendered pixels. Undo is off while previewing. Exactly one history entry per accepted resize (3 undo steps for 2 creates + 1 resize). Undo/redo repaint (`scenarios`). | `checks.circles`: real mouse drag, menu, dialog lifetime, undo |
| Cells | Formula shown in the editor. Cancel restores the value. Counted display writes (`grid_cell`, which `:cells` uses) per edit: 3 for a 3-cell chain, 0 for scrolling and for cancel. Editor text (`edit-text!`) and the restore after an edit also call `SetCellValue`, through `grid_editor_cell`, and are not counted. Errors propagate. A cycle shows `#cycle` and is repaired (`scenarios`, `grid`). | `checks.cells`, `cells-check` |

### Input is not matched

- **wx:** input is synthesized wx events (`test/cljn_wxwidgets/events.hpp`), and the popup menu is stubbed in the Circle Drawer scenario.
- **Qt:** Qt's checks send `QTest`-style events to real widgets.
- **Neither suite:** neither replays OS-level input. Real focus, keyboard and IME behavior were **not verified**: no manual test was recorded.

## Criteria

### Where does state live?

- **Shared:** both libraries keep domain state in one application atom. The toolkit owns text, caret, selection, scroll and focus.
- **wx mounted:** `:value` and `:selection` are controlled (README "State ownership"). The toolkit keeps text the user typed until the view's value changes.
  - **Grid:** keeps its last written `:cells` in the library's widget table. That copy is what makes write-only-changes possible.
  - **Edit text:** transient (`edit-text!`) and never stored.
- **Qt Cells:** stores display text in `QTableWidgetItem`s. The handles example blocks signals (`{:quiet true}`) so its own writes are not read back as edits.

### How hard is a change?

Lines below are non-blank, non-comment counts of the example file, excluding the shared domain.

| Example | wx handles | wx mounted | Qt handles | Qt mounted |
|---|---|---|---|---|
| Counter | 14 | 13 | 13 | 17 |
| Temperature | 16 | 14 | 15 | 18 |
| Flight | 28 | 22 | 31 | 34 |
| Timer | 38 | 37 | 31 | 33 |
| CRUD | 53 | 51 | 59 | 76 |
| Circle Drawer | 64 | 57 | 89 | – |
| Cells | 30 | 22 | 67 | – |

- **Cells:** wx is shorter because `Grid` owns the diff and the edit/restore cycle. Qt handles Cells does both in the example: `put-many!`, quiet writes, and a delegate hook for Escape.
- **Circle Drawer:** wx is shorter because the menu is one `popup-menu!` call. Qt declares `QMenu`/`QAction` natives.
- **Timer:** wx is longer because of the injectable clock.

### Does rendering disturb interaction?

- **wx:** the `typing` and `mounted` suites check caret and selection across unrelated re-renders, and `set!` never fires the widget's own events.
- **Cells:** scrolling causes 0 counted display writes. An edit writes only the changed cells (editor writes not counted). The mounted view compares up to 2600 strings per render instead.
- **Circle Drawer:** wx repaints the whole canvas on each change, as does Qt (`paint/update!`).

### How live is development?

Both support replacing a handler at the nREPL without reopening the window.

- **wx:** the `reload` suite (JIT) reloads the library and checks that live handles, layouts and mounted trees survive. A handler that throws is reported through the replaceable `on-error` and does not stop the loop (`lifecycle`). Mounted views re-render from a var. `./dev <example>` starts an nREPL.
- **Not compared:** recovery from a reload that fails to compile was not tested in either library.

### Are lifetimes predictable?

- **wx:**
  - Handles are checked: using a dead handle throws.
  - Timers never tick for a closing owner.
  - Late `gui` work never runs.
  - Closing a Dialog destroys it.
  - A mounted view returning `nil` destroys its widgets.

  These are covered by the `lifecycle`, `timers`, `dialog` and `mounted` suites.
- **Qt:** uses `QObject` parent ownership plus `qt/destroy!`. Its `checks.circles` asserts the dialog's lifetime.

### Can behavior be tested?

- **wx:**
  - Pure domain rules are tested in cljn-qt's `domain-check`, which shares the identical files.
  - The scenarios drive synthesized native events.
  - Painting is checked by rendering `:paint` into an offscreen `wxMemoryDC` and sampling pixels.
  - Requires an X server (Xvfb). wx/GTK has no offscreen platform equivalent to Qt's.
- **Qt:** runs with `offscreen`, so no display server is needed.

### What does customization cost?

| | wx | Qt |
|---|---|---|
| Painting | `:paint` + `wx/paint!` data commands, no C++ in the application; library adds about 60 lines of C++ (`paint_into`, polyline and background, mouse and key bindings) | `cljn-qt.paint` data commands, no C++ in the application |
| Editable grid | `Grid` adapter (36 lines of C++ plus 3 edit-event bindings, about 70 lines of ClojureNative); application uses data only | application calls `QTableWidget` through `native/with` and a delegate signal |
| Virtual (pull) grid | not available (needs a `wxGridTableBase` subclass) | `checks.cells-pull` / `domain/cells_pull` |

### How complex is the library?

| | ClojureNative | C++ |
|---|---|---|
| cljn-wxwidgets `src/` | 660 lines (`core` 573, `ui` 87) | 403 (`native.hpp`) |
| cljn-qt `src/` | 3519 | 3389 |

These totals are **not** equivalent features. cljn-qt also covers models, moc and signals, D-Bus, resources, tasks, dynamic classes and generated widget overrides. The comparison tables do not use them.

### What does it cost to run?

Same host, warm caches, 3 samples each; median (range).

| Measurement | wx | Qt |
|---|---|---|
| Routine checks, JIT `run-main` | 6.8 s (6.76–6.83): `cljn-wxwidgets.scenarios`, 14 scenario runs | 58.8 s (54.9–59.5): 4 check namespaces via `examples/7guis/run checks` |
| Same, AOT binary | 6.2 s (6.15–6.31): `target/scenarios` | not measured |
| `nix develop` overhead included | ~0.5 s | ~0.5 s |
| Resident memory 4 s after launch, AOT | counter 75.4 MB, circles 75.9 MB, cells 78.3 MB, mounted-cells 84.0 MB | counter 65.1 MB (binary built 2026-12-08, older than its sources) |
| AOT binary size | counter 11.3 MB, cells 12.4 MB | counter 11.1 MB |

The JIT rows are **not** matched work.

- **wx:** loads one namespace that runs all seven tasks in both styles.
- **Qt:** loads four namespaces, each paying JIT startup and compiling the larger library, and runs more checks, including model-tester checks.

Report them as an observation, not a ranking. A matched timing would need one Qt namespace running the same 14 scenarios. Clean-build and incremental-build times, and launch to first usable window, were not measured.

## Commands

```sh
# cljn-wxwidgets
nix develop -c ./run-tests                                    # 28 ok lines
nix develop -c sh -c 'source scripts/wx-flags.sh; GDK_BACKEND=x11 xvfb-run -a "$JANK" "${flags[@]}" run-main cljn-wxwidgets.scenarios'
nix develop -c sh -c 'GDK_BACKEND=x11 xvfb-run -a target/scenarios'
for f in examples/7guis/domain/*.jank; do cmp $f ../cljn-qt/$f; done

# cljn-qt
nix develop -c sh -c 'QT_QPA_PLATFORM=offscreen examples/7guis/run checks'
```

## Gaps

- Qt mounted Circle Drawer and Cells are unavailable, so those rows have no mounted comparison.
- wx has no virtual grid (pull Cells) and no reactive style.
- Timing is unmatched. Real-input and IME behavior were not automated in either library.
- macOS was not run (Phase 6).
