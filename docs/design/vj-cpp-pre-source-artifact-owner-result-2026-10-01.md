# C++ source and checked artifact dispatch

Current `run` dispatch in `src/main.cpp` has three relevant paths:

- An explicit checked artifact is authenticated and loaded, then sent to the
  product runner.
- A `.vj` entry may use its adjacent `.vjp` only when its checked package
  manifest matches the entry and reachable source set. Set
  `VJ_RUN_USE_ADJACENT_ARTIFACT=0` to force source checking.
- Otherwise, the CLI parses and checks source before preparing the checked
  component. Retired `.vjbc` and `.vjimg` inputs are rejected.

`VjCppProductSession` in `engine/cpp/src/cpp_product_runner.cpp` creates the
same `ComponentProductSession` for checked source and loaded component programs.
The 2026-10-01 record's claim that adjacent artifact selection had been removed
is stale: the current adjacent handoff is a checked, manifest-authenticated
`.vjp` path, distinct from the retired legacy selection it described.

The original record reported a 23.2% startup reduction and included five-strategy
workload tables, but the referenced source, correctness, lifecycle and comparison
acquisitions are unavailable in this checkout. Those values are not current
performance evidence or a reproducible qualification. Complete application
lifecycle equivalence is not established by this source map.
