# C++ aggregate layout ownership

`CheckedAggregateLayoutPlan` derives compilation-owned record, array and variant
layout descriptors from the checked type graph. It assigns aggregate identities
before resolving recursive descriptors. Runtime value stores prepare and publish
layout batches transactionally; execution validates aggregate kind, identity and
value shape at the owning heap boundary.

The registered `checked_value_layout_test.cpp`,
`aggregate_layout_publication_test.cpp`, and `immutable_aggregate_test.cpp` cover
layout construction, recursive graphs, invalid descriptors, publication
rollback and aggregate value behavior. This boundary alone does not establish
source transport or application performance.
