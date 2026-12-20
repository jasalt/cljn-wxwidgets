# 7GUIs in cljn-wxwidgets

Target: all [seven tasks](https://eugenkiss.github.io/7guis/tasks) in both `handles/` and `mounted/`, then selected reactive experiments. Run the handles Counter from the repository root with `nix develop -c ./dev counter` (nREPL) or `nix develop -c ./run counter` (AOT). To change the increment without resetting the count, evaluate:

```clojure
(let [{:keys [button field]} @handles.counter/controls]
  (cljn-wxwidgets.core/on! button :click
    (fn [_] (cljn-wxwidgets.core/set! field :value (str (swap! handles.counter/n + 10))))))
```
 See the [comparison protocol](../../docs/research/comparison.md).

## Timer clock

Both Timer variants measure elapsed time with `support/clock.jank` (`std::chrono::steady_clock`, copied from `cljn-qt`), because a tick is only a wakeup. `open!` takes an optional clock, so `test/cljn_wxwidgets/scenarios.jank` checks elapsed time and progress at fixed fake timestamps.

## Shared domain logic

`examples/7guis/domain/` is manually synchronized with the same directory in `cljn-qt`. Initial copy: `cljn-qt` at `02ea09f` (see [source license](LICENSE.domain)). Neither project loads the other's files. Keep toolkit dependencies outside `domain/`. Apply domain changes to both copies and compare them before comparing toolkit results. From the parent of both checkouts:

```sh
diff -ru cljn-qt/examples/7guis/domain cljn-wxwidgets/examples/7guis/domain
```
