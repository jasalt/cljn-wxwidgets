# Downcasting a C++ base pointer from ClojureNative

Status: local draft, not filed. Overlaps the earlier unfiled draft [`jankyard/docs/upstream-issues/2026-12-02-jank-cpp-cast-downcast`](../../../../jankyard/docs/upstream-issues/2026-12-02-jank-cpp-cast-downcast/README.md) (same bug with a toolkit-free repro, plus two enum cases). File one issue, not two: use that draft's repro and add the wx context, the `void*` hazard and the proposal below.

Duplicate check, 2026-12-20, `clojurenative/clojurenative` issues and PRs searched for "cast", "downcast", "dynamic_cast", "static_cast": no match. Related, closed: #482 (`void*` to `char*`), #656 (`cpp/unsafe-cast`), #659 (`cpp/cast` robustness), #1147 (`nullptr` to array).

## Current behavior

[`current.jank`](current.jank), run with `./run.sh` (needs `JANK`, `WX` and Xvfb). Tested with ClojureNative `kvymx…-jank-git` and nixpkgs wxwidgets 3.2.11, both on glibc 2.42:

```text
cpp/cast rejected:        true
cpp/unsafe-cast rejected: true
helper value:             start
void* route gives the right wxTextEntry*? false
```

- `cpp/cast` and `cpp/unsafe-cast` both reject `wxWindow*` → `wxTextCtrl*`, which `static_cast` and a C-style cast accept in C++.
- The usable workaround is a C++ helper per target type: `dynamic_cast<wxTextCtrl *>(w)`.
- `cpp/cast` to `void*`, then `cpp/unsafe-cast` to the derived type, is accepted. It is wrong whenever the base is not at offset 0. `wxTextCtrl` derives from both `wxControl` and `wxTextEntry`, and that route yields a bad `wxTextEntry*`. This is a silent memory-safety trap, not a workaround.

## Proposed behavior

[`proposed.jank`](proposed.jank) (does not run today):

```clojure
(cpp/cast (:* cpp/wxTextCtrl) w)           ; static_cast: unchecked, correct offsets
(cpp/dynamic-cast (:* cpp/wxTextCtrl) w)   ; checked: nullptr when w is another type
```

1. **`cpp/cast` follows `static_cast`, as the book already says.** When both types are pointers to classes and the target's class derives from the source's, accept the cast. This is a local change in `analyze_cpp_cast` (`compiler+runtime/src/cpp/jank/analyze/processor.cpp`): a branch using CppInterOp's existing `IsSubclass` on the pointee scopes. The cast can emit through the existing `cpp_unsafe_cast` IR node. Its codegen, `(T)(value)`, is a C-style cast, which for related classes is a `static_cast` and adjusts the pointer. The same branch covers integer → enum and scoped enum → integer from the jankyard draft. Alternatively, ask Clang directly with `Sema::BuildCXXNamedCast(tok::kw_static_cast, …)` in CppInterOp, in the style of `IsCStyleConvertible`. That matches C++ exactly, at the cost of a CppInterOp change.
2. **`cpp/unsafe-cast` accepts the downcast too.** A C-style cast compiles in C++. `IsCStyleConvertible` returns false here; why needs investigation. A null-literal dummy expression of a class-pointer type is a likely suspect.
3. **Optional, separate: `cpp/dynamic-cast`.** It is a new special form (analyzer, IR, codegen), so it is larger. Propose only after 1 lands.

With 1 alone, cljn-wxwidgets needs no per-type C++ helpers. The handle table knows each widget's type, and wx's own check `(cpp/.IsKindOf w (cpp/wxCLASSINFO …))` can guard the unchecked cast where needed.

## Contribution route

Branch from `origin/main` in `../clojurenative`. Add an analyzer test next to the existing `cpp/cast` tests, using the toolkit-free shape/circle example, including a second-base case like `square : mixin, shape`. Then build with the same Nix flake cljn-wxwidgets uses (see the [plan](../../plan.md#tooling)) and rerun `current.jank` against it.
