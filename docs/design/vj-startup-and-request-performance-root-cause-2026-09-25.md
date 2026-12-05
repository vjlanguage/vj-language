# Startup and Request Performance Checkpoint

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> September 2026 performance profiles and acquisition receipts are not present
> at their cited paths in this checkout. Their measurements and causal
> conclusions are omitted; this page retains source-backed regression owners.

The focused warm-run probe
[`check_vj_warm_reflect_dependency.py`](../../scripts/checks/runtime/check_vj_warm_reflect_dependency.py)
checks that an ordinary `vj run` of an entry importing `std.reflect` succeeds
across cold, immediate warm, settled warm, and adjacent-artifact-disabled
invocations. It requires a reusable artifact on later invocations. This is a
bounded dependency-retention probe, not a reproduction of historical timing or
publication-order experiments.

The current cache selector reads the entry manifest in
[`run_prepared_selector.hpp`](../../include/vj/run_prepared_selector.hpp).
The staging cache-reuse probe
[`check_stage12_2_default_cache_reuse.py`](../../scripts/checks/stages/check_stage12_2_default_cache_reuse.py)
checks default cold/warm execution and startup-phase traces. These checks do not
establish comparative performance.

VM behavior tests cover swept-slot reuse while survivors pin pages and
per-owner object-list isolation in
[`test_vm.cpp`](../../tests/vm/test_vm.cpp). The heap implementation needed to
attribute these results to a specific internal mechanism is not present in the
tracked source tree; the tests establish the exercised behavior only.
