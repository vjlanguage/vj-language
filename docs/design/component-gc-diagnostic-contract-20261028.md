# Component GC Diagnostic Extension

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Status: proposed. Nonzero C++ component metrics and runtime-owner snapshots are
not implemented.

## Required behavior

- Read snapshots from the component heap, Task store, environments, and completed joint collections.
- Distinguish current counts from cumulative allocation and free counts.
- Failed publication or collection must not advance committed totals.
- Metric reads must not mutate roots or collection state.
- Do not expose aggregate byte totals until shared-storage accounting is defined.
- Acceptance must observe allocation, rooted survival, unrooted collection, Task/environment records, slot reuse, and failed collection; source and artifact runs must return the same schema and owner snapshot.

## Current owners and baseline

- [Component host executor](../../engine/cpp/include/vj/component_host_executor.hpp)
- [Source/artifact contract fixture](../../tests/misc/testGcComponentProductContract.vj)
- [Source/artifact contract check](../../scripts/checks/language/check_vj_gc_component_contract.sh)
