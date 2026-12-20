# Timed `deref` returns `nil` without waiting

Status (2026-12-20): **local only**. Publication explicitly deferred by the project owner. Do not file an issue or open a PR.

Duplicate check, 2026-12-20: GitHub search of `clojurenative/clojurenative` issues and PRs for "deref timeout", "deref timeout-ms", "IBlockingDeref" and "deref promise timeout". No issue reports this. Related: #841 enabled the `realized?` test and touched promise/future realization, not timed `deref`. `../jankyard/docs/upstream-issues/` has no draft on the topic.

## Summary

`(deref ref timeout-ms timeout-val)` has an empty body in `clojure.core`, so it returns `nil` immediately for every reference. It neither waits nor returns the value or `timeout-val`. No error is raised, so callers silently read a delivered value, a completed future and a timeout all as `nil`.

```clojure
(deref (promise) 50 :timeout)                      ; => nil, expected :timeout
(let [p (promise)] (deliver p 1) (deref p 50 :t))  ; => nil, expected 1
(deref (future 3) 1000 :t)                         ; => nil, expected 3
```

## Reproduction

[`repro.jank`](repro.jank) depends only on `clojure.core`:

```sh
jank run repro.jank
```

Output with ClojureNative from `origin/main` `5756c34b4` (2026-12-17); the same with the `llm-wxwidgets-support` worktree:

```text
FAIL pending promise, 50 ms      => nil  expected :timeout
FAIL delivered promise           => nil  expected :value
FAIL completed future            => nil  expected :done
FAIL running future, 50 ms       => nil  expected :timeout
FAIL waits about 200 ms          => false  expected true
```

Clojure prints `ok` for all five lines.

## Cause

`compiler+runtime/src/jank/clojure/core.jank`, unchanged on `origin/main`:

```clojure
(defn deref
  ...
  ([ref]
   (cpp/jank.runtime.deref ref))
  ; TODO: Blocking.
  ([ref timeout-ms timeout-val]
   ;(if (instance? clojure.lang.IBlockingDeref ref)
   ;  (.deref ^clojure.lang.IBlockingDeref ref timeout-ms timeout-val)
   ;  (deref-future ref timeout-ms timeout-val))
   ))
```

The three-argument arity is the commented-out Clojure JVM body, so it evaluates to `nil`. The docstring still promises the Clojure behaviour.

## Impact

Bounded waits are how GUI code calls the UI thread from the REPL without hanging it. cljn-wxwidgets needed a native workaround, `cljnwx::wait_for` (below). Code ported from Clojure (`(deref p ms ::timeout)` in tests and worker pools) misbehaves silently instead of failing.

## Proposed fix

1. **Runtime:** add `object_ref deref(object_ref ref, object_ref timeout_ms, object_ref timeout_val)` to `jank::runtime` (`core.hpp`/`core.cpp`) and call it from the three-argument arity.
2. **Promise:** `obj::promise` already has `state` and a `condition_variable_any sync`. A timed variant is `sync.wait_until(lock, deadline, ready?)`, returning `val` or `timeout_val`. This is the workaround below, moved into the runtime.
3. **Future:** `obj::future::deref` blocks in `std::thread::join`, which has no timeout. Give `future` a condition variable notified where `core.cpp` sets `future_status::done` or `cancelled`, then wait on it with a deadline. A timeout returns `timeout_val` and leaves the thread running, as Clojure does. On success, keep the current join so the error is rethrown.
4. **Other references:** Clojure's `IBlockingDeref` covers only promises and futures. Anything else should throw, like Clojure's `ClassCastException`, rather than return `nil`.
5. **Tests:** the five cases from `repro.jank`. Also check that a future failing within the timeout rethrows, and that `(deref p 0 v)` on a pending promise returns `v` at once.

## Workaround in use

cljn-wxwidgets ([`src/cljn_wxwidgets/native.hpp`](../../../src/cljn_wxwidgets/native.hpp), `cljnwx::wait_for`) waits on the promise's own condition variable:

```cpp
inline object_ref wait_for(object_ref value, long ms, object_ref timeout) {
  using namespace jank::runtime;
  auto p = expect_object<obj::promise>(value);
  auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
  auto state = p->state.wlock();
  bool ready = p->sync.wait_until(state.as_lock(), deadline, [&] {
    return state->status == obj::promise_status::ready;
  });
  return ready ? state->val : timeout;
}
```

There is no equivalent for futures without runtime changes. Deliver a promise from inside the future and wait on that.
