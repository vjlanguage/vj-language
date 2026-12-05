# Match binding storage ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

When the C++ IR builder allocates a match-pattern binding, it requires an
owning scope and searches for reusable symbol or local slots only above that
scope’s watermarks. This allows alternatives within one arm to share a binding
while keeping outer slots outside the search.

Owner: [ir_builder.cpp](../../src/ir/ir_builder.cpp).

The [testPatternRuntimeContract.vj](../../tests/bugs/testPatternRuntimeContract.vj) fixture exercises enum payload, struct,
array, tuple, guard, and OR-pattern bindings. It does not reproduce the dated
same-name outer-slot collision report. The cited before/after acquisitions are
absent, so the original defect and its historical build receipts are not
independently established by this record.
