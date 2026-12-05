# Warm-start source identity

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

The current checked-artifact path computes a canonical payload digest and records
digests for the reachable source files and package manifests in
[`src/main.cpp`](../../src/main.cpp). Ordinary launch rechecks source content;
size and modification time alone do not authorize reuse. A mismatch invalidates
the rebuildable adjacent artifact and returns to source compilation. These
digests affect cache admission, not a separate compiler/runtime-binary identity.

[`include/vj/run_compiler_identity.hpp`](../../include/vj/run_compiler_identity.hpp)
contains a parallel compiler/runtime hashing implementation, but no current
source include or call site was found for it. The 2026-09 benchmark and trace
section cites an unavailable acquisition and does not establish current startup
cost. See the [artifact source-identity record](vj-artifact-source-identity-validation-2026-09-26.md)
for the current invalidation contract.
