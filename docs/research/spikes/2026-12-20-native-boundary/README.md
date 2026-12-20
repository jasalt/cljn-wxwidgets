# Spike: native boundary (2026-12-20)

Question: how much of a wxWidgets binding can be plain `cpp/` interop from ClojureNative, and what needs a C++ header? Answers plan item 11 in [the plan](../../../plan.md#native-boundary-one-small-c-header).

Run (Linux, Xvfb, host wxGTK 3.2.9, ClojureNative from the `cljn-qt` Nix pin patched for host libraries):

```sh
JANK=/path/to/patched/jank ./run.sh
```

All eight checks in [`spike.jank`](spike.jank) passed.

## Findings

| Question | Result |
|---|---|
| Can ClojureNative load wx? | Host wx 3.2.9: yes, with a ClojureNative binary patched to the host loader, as `cljn-qt/build.sh` does. The unpatched Nix binary cannot resolve host wx symbols. wx from the `cljn-qt` nixpkgs pin needs glibc 2.43, newer than that ClojureNative build provides. The local `../clojurenative` build crashed even on `(println "hi")`. |
| Direct `cpp/` calls | Constructors, `new`, member calls, `wxString` conversion and `ChangeValue`/`GetValue` work. |
| Downcasts | `cpp/cast` from `wxWindow*` to `wxTextCtrl*` is rejected, as with Qt. One C++ helper per type is needed. |
| Event to ClojureNative | `Bind` with a lambda capturing only the id, calling a ClojureNative var: works. Replacing the ClojureNative handler needs no rebinding. |
| App startup | `wxEntryStart` alone asserts in GTK display code. An explicit `wxApp::SetInstance(new wxApp)` first fixes it. |
| `wxWeakRef` handles | Cleared immediately for children. A top-level `Destroy()` is deferred until the event loop idles; its children are then cleared too. |

## Consequence

Use one small C++ header for the boundary: startup and loop, id table, event bridge, conversions and per-type cast helpers. Keep everything else (handler tables, options, layout, reconciliation) in ClojureNative. Library code may call wx through `cpp/` on objects obtained from the helpers. Avoid `cpp/raw` in library namespaces; keep C++ in the header so changes are visible to the rebuild check.
