# Spike: native boundary (2026-12-20)

Question: how much of a wxWidgets binding can be plain `cpp/` interop from ClojureNative, and what needs a C++ header? Answers plan item 11 in [the plan](../../../plan.md#native-boundary-one-small-c-header).

Run (Linux, Xvfb) from the repository root, using the flake's ClojureNative and wx (see the [plan](../../../plan.md#tooling)):

```sh
nix develop -c docs/research/spikes/2026-12-20-native-boundary/run.sh
```

All eight checks in [`spike.jank`](spike.jank) passed, first with host wx 3.2.9 and a ClojureNative binary patched to the host loader, then with the flake (ClojureNative `llm-wxwidgets-support` and wx 3.2.12 from one nixpkgs).

## Findings

| Question | Result |
|---|---|
| Can ClojureNative load wx? | Yes when both share one glibc: ClojureNative and wx from the same nixpkgs revision (tested with `02f5696b` and `1e69be93`), or host wx 3.2.9 with ClojureNative patched to the host loader, as `cljn-qt/build.sh` does. Mixing fails: the first attempt used a stale ClojureNative build on glibc 2.42 with wx built against 2.44. The cmake build in `../clojurenative/compiler+runtime/build` crashed even on `(println "hi")`. |
| Direct `cpp/` calls | Constructors, `new`, member calls, `wxString` conversion and `ChangeValue`/`GetValue` work. |
| Downcasts | `cpp/cast` from `wxWindow*` to `wxTextCtrl*` is rejected, as with Qt. One C++ helper per type is needed. |
| Event to ClojureNative | `Bind` with a lambda capturing only the id, calling a ClojureNative var: works. Replacing the ClojureNative handler needs no rebinding. |
| App startup | `wxEntryStart` alone asserts in GTK display code. An explicit `wxApp::SetInstance(new wxApp)` first fixes it. |
| `wxWeakRef` handles | Cleared immediately for children. A top-level `Destroy()` is deferred until the event loop idles; its children are then cleared too. |

## Consequence

Use one small C++ header for the boundary: startup and loop, id table, event bridge, conversions and per-type cast helpers. Keep everything else (handler tables, options, layout, reconciliation) in ClojureNative. Library code may call wx through `cpp/` on objects obtained from the helpers. Avoid `cpp/raw` in library namespaces; keep C++ in the header so changes are visible to the rebuild check.
