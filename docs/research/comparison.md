# Comparing ClojureNative GUI libraries with 7GUIs

Compare the cost of expressing the same interactions, not visual similarity or API coverage. Use the [7GUIs specification](https://eugenkiss.github.io/7guis/tasks) and [shared domain rules](../../examples/7guis/README.md). These are proposed checks, not results.

## Matched cases

Compare handles against handles and mounted against mounted. Record missing variants as unavailable (currently Qt lacks mounted Circle Drawer and Cells). Also compare the two styles within each toolkit. Keep reactive experiments separate: change one decision at a time, name the baseline and state the expected benefit.

| Task | Interaction to replay | Evidence to collect |
|---|---|---|
| Counter | Click repeatedly, then replace the handler at the REPL and click once | One transition per click, latest handler only, window and count retained |
| Temperature Converter | Edit both directions, including partial numbers and mid-string edits | Exact active text and caret, converted peer value, no edit echo |
| Flight Booker | Switch trip type, type invalid dates and reverse the date order, then repair and book | Raw input retained, validation and enablement agree, one booking using the clicked snapshot |
| Timer | Change duration while running, reset, close while ticking | Elapsed and progress at fixed timestamps, no callback after disposal |
| CRUD | Filter, select, rename across the filter boundary and delete | Selected record identity, visible rows, editor contents and focus |
| Circle Drawer | Create overlapping circles, resize with many slider moves, undo and redo | Hit target, preview, one history entry per accepted resize, repaint correctness |
| Cells | Enter a formula chain, edit its source, introduce and repair a cycle, scroll away and back | Formula versus display text, affected values, errors, recomputation and native writes |

## Comparison criteria

| Question | Record for each implementation |
|---|---|
| Where does state live? | For each mutable property, name its owner (application, toolkit, shared), writers, derived copies and synchronization points. |
| How hard is a change? | Trace one input to all visible effects. Count handlers, explicit writes and places to edit for the same requirement change. Note toolkit knowledge needed. |
| Does rendering disturb interaction? | Compare cursor, selection, focus and scroll before and after unrelated updates. Count redundant writes and feedback events. |
| How live is development? | Replace a handler and view without reopening the window. Record lost state, required restarts and error recovery. |
| Are lifetimes predictable? | Repeat mount/close cycles. Check live handles, watches, timers, event subscriptions and stale callbacks after draining queued work. |
| Can behavior be tested? | Separate pure rule tests, simulated native input, direct handler calls and manual checks. Note display requirements and nondeterminism. |
| What does customization cost? | For painting and editable grids, separate application code, toolkit-specific adapters and raw C++ needed by the application. |
| How complex is the library? | Compare equivalent features only. Report ClojureNative and C++ source sizes separately, excluding shared domain, generated files and tests. Explain special cases, not just totals. |
| What does it cost to run? | Clean and incremental build time, launch to first usable window, idle and post-scenario resident memory. Separate JIT/nREPL from AOT. |

## Reporting

Record both revisions, domain diff, OS, display backend, toolkit and compiler versions, build flags, commands, scenario inputs, expected and actual states, and evidence (assertions, traces or screenshots). Use identical data, window sizes and input sequences. Check real input separately from synthetic dispatch, especially for focus and editing. For timing, use the same host, separate cold and warm runs, and report sample count, median and range. Do not rank unmatched environments or combine correctness and speed into a single score.

## Research reference

Ignatoff, Cooper & Krishnamurthi, [*Crossing State Lines*](https://cs.brown.edu/people/sk/Publications/Papers/Published/ick-adapt-oo-fwk-frp/paper.pdf), §§3–4 and the spreadsheet example, integrates FrTime with MrEd, based on wxWindows. Distinguish the current text value, edit occurrences and application replacements. Test whether that distinction simplifies Temperature Converter and Cells without losing toolkit-managed interaction state. The paper motivates the experiment; it does not prescribe a modern wxWidgets API.
