# Experiment: an optional reactive layer outside core (2026-12-20)

**Question:** do one-way derived values and shared editable bindings beat the atom-based examples on feedback, ordering and cleanup? Motivated by Ignatoff, Cooper & Krishnamurthi, *Crossing State Lines* §§3–4 (see [comparison.md](comparison.md#research-reference)) and the README section "State ownership".

**Scope:** the layer is an experiment in `examples/research/reactive.jank`, not part of the library. Measurements come from `test/cljn_wxwidgets/reactive_experiment.jank`, which is opt-in:

```sh
nix develop -c ./run-tests reactive-experiment
```

Each measurement changes one decision against a named baseline.

## 1. Derived values: propagation order

- **Baseline:** derived values wired with `add-watch`, each recomputing as soon as a source changes (policy `:watch`). This is what an application writes by hand when one atom feeds another.
- **Change:** policy `:ordered`. Source changes inside `transact!` only mark dependents. Each dependent then recomputes once, lowest rank first.

**Case:** a diamond, `b = a+1`, `c = 2a`, `d = b+c`. Set `a` to 2, 3 and 4. An observer records every value of `d`. The correct values are 7, 10 and 13.

| Policy | Values of `d` observed | Glitches | Derived writes |
|---|---|---|---|
| `:watch` (baseline) | 5 7 8 10 11 13 | 3 | 12 |
| `:ordered` | 7 10 13 | 0 | 9 |

**Result:** the baseline shows an inconsistent `d` after every change, because `b` has updated and `c` has not. A view watching `d` would render it. The ordered policy removes the glitches and a quarter of the writes.

**Cost:** writes must go through `transact!`. A plain `reset!` outside it falls back to immediate recomputation, so the guarantee depends on discipline at every write site.

**The examples don't glitch today:** they keep one atom per window and derive everything inside the view function. Mounted refreshes are coalesced through `later!`, so the view sees one consistent snapshot. The glitch appears only once state is split across several atoms.

## 2. Cells: breadth-first vs dependency-ordered propagation

- **Baseline:** `domain.cells/edit`, which propagates breadth first.
- **Change:** `domain.cells/edit-ordered`, with the same formula language and table.

**Case:** a sheet with `A0=1`, `B0=A0+1`, `C0=2*A0`, `D0=B0+C0`, `E0=D0+B0`. Edit `A0` to 5.

| Propagation | Cells evaluated | `E0` |
|---|---|---|
| breadth-first (baseline) | 7 | 22 |
| dependency-ordered | 5 | 22 |

**Result:** values are the same, and the ordered version does 2 fewer evaluations. The diamond's join (`D0`) and its dependent are each evaluated once.

**Effect on native writes: not measured here.** This experiment counts domain evaluations only. Expected to be none, because the Grid writes only cells whose display text changed (counted display writes in the `grid` and `scenarios` suites), so extra evaluations that produce the same text never reach wx. This is the same trade-off cljn-qt reports for `reactive.cells`. Ordering is a domain decision and needs no toolkit layer.

## 3. Shared editable binding: Temperature Converter

- **Baseline:** `mounted.temperature`, one atom with a controlled `:value`. Each edit is stored from `:edit` and the view writes the peer. The library already compares text before writing and writes with `ChangeValue`.
- **Change:** `bind-text!`, which separates the three things the paper distinguishes:
  - the control's current text, owned by wx while the user types;
  - edit occurrences, the `:edit` events passed to `on-edit`;
  - application replacements, atom changes written with `set!`, which never fires `:edit`.

**Case:** type "1", "0", "0" into Celsius one character at a time, then replace Fahrenheit with "32" from the application. Finally destroy the window.

| Measurement | Result |
|---|---|
| Celsius text and caret after typing | "100", caret 3 |
| Fahrenheit after typing | "212" |
| After the replacement | Celsius "0", Fahrenheit "32" |
| Edit occurrences | 3 (one per typed character) |
| Echoes (edits caused by application writes) | 0 |
| Bindings left after destroying the window | 0 |

**Mutation:** dropping the binding's `:destroy` cleanup leaves 2 bindings alive and fails the check. Cleanup has to be tied to the widget's lifetime explicitly. An `add-watch` on an application atom outlives the window otherwise.

**Result:** the binding is correct, but **it is not shown to be better than the baseline.** The baseline was not run in this experiment. Its no-echo and caret results come from separate suites (`typing`, `scenarios`), not from a side-by-side run with the same input. The bindings count above is the binding's own cleanup counter, not an inspection of the atom's watches. Each edit also queues a `later!` write of its value, so fast typing without the loop running in between could replay stale text. That was not tested. The binding saves one `:on {:edit ...}` per field but adds a second update path (a watch plus `later!`) beside the mounted view. A property can then be written by both, so the "one owner per property" rule from the README no longer holds.

## Conclusions

1. **No reactive layer in core.** For the 7GUIs tasks the single-atom design already gives what the paper's separation is for: no feedback, an unchanged caret, and cleanup tied to the mount. A layer would add a second way to write the same property.
2. **Ordering matters only with several atoms.** If an application splits state across atoms that derive from each other, it needs a transaction (as in `:ordered`) to avoid glitches. That can stay an application library, because it needs nothing from wx.
3. **Cleanup is the real hazard:** any watch on an application atom must be removed on `:destroy`. Experiment 3's mutation shows a leak otherwise. The library already does this for mounts and timers, and an external layer must do the same.
4. **Cells ordering is a domain choice:** `edit-ordered` saves evaluations. Its effect on native writes was not measured, but the Grid's diff should hide it.

## Threats to validity

- Scope: these are three small probes. They support a preliminary decision (no layer in core), not a full comparison. The cases are small and synthetic, and the counts come from a single run. They are deterministic, so they are reproducible, but no timing was measured.
- Typing uses `WriteText` on the control (`wxtest.type`), not OS keyboard input.
- `:ordered` was not tried in the examples themselves, because they have only one atom each.
