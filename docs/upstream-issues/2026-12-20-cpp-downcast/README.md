# Downcasting a C++ base pointer from ClojureNative

Status (2026-12-20): **local only**. Publication explicitly deferred by the project owner. Do not file an issue or open a PR.

Overlaps the earlier unfiled draft [`jankyard/docs/upstream-issues/2026-12-02-jank-cpp-cast-downcast`](../../../../jankyard/docs/upstream-issues/2026-12-02-jank-cpp-cast-downcast/README.md) (same bug with a toolkit-free repro, plus two enum cases). These are one report: the [toolkit-free reproduction](../../../../jankyard/docs/upstream-issues/2026-12-02-jank-cpp-cast-downcast/repro.jank) covers `shape*` → `circle*`, `int` → `weight` and scoped `perms` → `int`. The wx case below adds a secondary base, where losing the pointer adjustment gives a silently wrong result.

Duplicate check, 2026-12-20, `clojurenative/clojurenative` issues and PRs searched for "cast", "downcast", "dynamic_cast", "static_cast": no match. Related, closed: #482 (`void*` to `char*`), #656 (`cpp/unsafe-cast`), #659 (`cpp/cast` robustness), #1147 (`nullptr` to array).

## Current behavior

[`current.jank`](current.jank), run with `./run.sh current` (needs `JANK`, `WX_CONFIG` and Xvfb). Tested with ClojureNative `4rqk5…-jank-git` (origin/main era) and nixpkgs wxwidgets 3.2.12, both on glibc 2.44:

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

With 1 alone, cljn-wxwidgets would need no per-type C++ helpers.

## Implementation

Commit `a98db7e29` on branch `llm-wxwidgets-support` (`../clojurenative-wxwidgets`, pushed to the personal fork `jasalt/clojurenative`, not upstream). It takes the `Sema::BuildCXXNamedCast` route from proposal 1, but inside ClojureNative instead of CppInterOp: a new `cpp_util::is_static_castable` (`compiler+runtime/src/cpp/jank/analyze/cpp_util.cpp`) builds `static_cast<T>(e)` on an lvalue `OpaqueValueExpr` of the source type under an `SFINAETrap`. `analyze_cpp_cast` tries it last, after constructors, implicit and trait conversions, and emits the existing `cpp_unsafe_cast` node. `analyze_cpp_unsafe_cast` also accepts anything it accepts.

Clang keeps enforcing the rules, so these are still rejected: unrelated classes, a downcast from a virtual base, and dropping const with `cpp/cast`. Tests in `compiler+runtime/test/jank/cpp/cast/`: `pass-base-pointer-to-derived-pointer`, `…-with-offset` (second base), `pass-base-reference-to-derived-reference`, `pass-int-to-enum`, `pass-scoped-enum-to-int`, `fail-unrelated-class-pointers`, `fail-derived-from-virtual-base`, `fail-drop-const`, plus `unsafe-cast/pass-base-pointer-to-derived-pointer`. The full suite passes: 931 jank files, 128 doctest cases, both in a cmake build and in the Nix package build. The book's `cpp-interop/cast.md` documents the downcast.

[`fixed.jank`](fixed.jank), run with `./run.sh fixed` and `JANK` set to a build of that branch:

```text
value: ä
wxTextEntry* matches C++? true
unrelated class still rejected? true
```

Left open, both pre-existing and outside this fix:

- `IsCStyleConvertible` still rejects things a C-style cast allows. For example, `cpp/unsafe-cast` rejects a downcast that also drops const (`b const*` → `d*`), and casts between unrelated class pointers, although the book says `cpp/unsafe-cast` handles the latter.
- `cpp/dynamic-cast` (proposal 3). The handle table knows each widget's type, and wx's own check `(cpp/.IsKindOf w (cpp/wxCLASSINFO …))` can guard the unchecked cast where needed.

## Contribution route

If the issue is filed and the maintainers want a PR, the commit above is the starting point. It is one commit on `origin/main` with tests and docs. cljn-wxwidgets built against it until 2026-12-23; it now uses upstream ClojureNative and typed accessors in `native.hpp`.
