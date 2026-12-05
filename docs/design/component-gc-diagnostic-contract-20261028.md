# Component GC Diagnostic Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Status: proposed contract; nonzero ComponentProductSession metrics remain
unimplemented. This record covers the selected C++ product path.

## Current behavior

[`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp)
returns zero for valid GC metric IDs 1–21 and emits an all-zero report. Unknown
IDs return -1. [`testGcComponentProductContract.vj`](../../tests/misc/testGcComponentProductContract.vj)
checks invalid IDs, nonnegative values, and report shape; it does not detect
valid metrics that remain zero. The Rust engine has a separate zero-valued
implementation and is not evidence of C++ product diagnostics.

## Required contract

Read snapshots from the component runtime owners: heap, Task store, environments,
and completed joint collections. Distinguish current counts from cumulative
allocation/free counts. Failed publication or collection must not advance
committed totals. Metric reads must not mutate roots or collection state. Do not
report aggregate byte totals until shared-storage accounting is defined.

Acceptance must observe metric changes across allocation, rooted survival,
unrooted collection, Task/environment records, slot reuse, and failed collection;
source and artifact execution must return the same schema and owner snapshot.
This proposal does not claim implementation or performance acceptance.
