# 7GUIs in cljn-wxwidgets

Target: all [seven tasks](https://eugenkiss.github.io/7guis/tasks) in both `handles/` and `mounted/`, then selected reactive experiments. Run the handles Counter from the repository root with `nix develop -c ./dev counter` (nREPL) or `nix develop -c ./run counter` (AOT). To change the increment without resetting the count, evaluate:

```clojure
(let [{:keys [button field]} @handles.counter/controls]
  (cljn-wxwidgets.core/on! button :click
    (fn [_] (cljn-wxwidgets.core/set! field :value (str (swap! handles.counter/n + 10))))))
```
 See the [comparison protocol](../../docs/research/comparison.md).

## Circle Drawer

Both versions paint `domain.circles/draw-commands` in a `Canvas` `:paint` handler and open the diameter dialog from a native popup menu. The dialog is modeless: the slider previews the diameter live, and closing the dialog commits it as one undo step. The mounted version mounts the dialog separately, with a view that returns `nil` when no preview is active. Painting is not a property, so it repaints from a watch on the history.

## Cells

Both versions show `domain.cells` display values in a plain `Grid`. Opening a cell's editor shows its formula (`wx/edit-text!` in `:edit-start`). Committing runs `domain.cells/edit`, and the Grid writes only the cells whose text changed: the scenario counts these display writes per edit (editor text and the restore after an edit are not counted). The mounted version derives `:cells` (up to 2600 entries) on every render, and the Grid compares them with what it last wrote. The pull variant (`domain/cells_pull.jank`, a virtual table) would need a `wxGridTableBase` subclass and is not ported.

## Timer clock

Both Timer variants measure elapsed time with `support/clock.jank` (`std::chrono::steady_clock`, copied from `cljn-qt`), because a tick is only a wakeup. `open!` takes an optional clock, so `test/cljn_wxwidgets/scenarios.jank` checks elapsed time and progress at fixed fake timestamps.

## Shared domain logic

`examples/7guis/domain/` is manually synchronized with the same directory in `cljn-qt`. Initial copy: `cljn-qt` at `02ea09f` (see [source license](LICENSE.domain)). Neither project loads the other's files. Keep toolkit dependencies outside `domain/`. Apply domain changes to both copies and compare them before comparing toolkit results. From the parent of both checkouts:

```sh
diff -ru cljn-qt/examples/7guis/domain cljn-wxwidgets/examples/7guis/domain
```
