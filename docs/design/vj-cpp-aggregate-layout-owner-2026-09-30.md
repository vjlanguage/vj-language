# C++ aggregate layout ownership

`CheckedAggregateLayoutPlan` derives compilation-owned record, array and variant
layout descriptors from `CheckedTypeGraph`. It assigns layout IDs to canonical
aggregate nodes before building descriptors, so recursive references can resolve.
`CheckedAggregateLayouts` prepares store-local bindings and descriptors; commit
publishes the batch to `ValueStore`. Withdrawing a prepared batch leaves existing
layouts available and publishes none of the candidate batch.

`checked_value_layout_test.cpp` covers runtime value layouts.
`aggregate_layout_publication_test.cpp` covers recursive bindings, withdrawn
plans, allocation-failure rollback, and publication. `immutable_aggregate_test.cpp`
covers snapshot behavior in `ValueStore`. These tests cover the named paths only;
they do not establish source transport or application performance.
