# Canonical checked value flow

<!-- VJ-DOC-SCOPE: current source and test contract; reviewed 2026-12-05 -->

`ComponentValueAccess::CanonicalValue` is created only from an initialized
value inside its physical execution borrow. It is noncopyable and nonmovable,
and carries the borrow epoch and canonical shape. Projection checks the borrow,
child layout, and active variant/optional alternative. Publication checks the
same borrow and destination shape before committing through the canonical frame
owner. Raw external values continue through the checked publication path.

Owners and executable contract:

- [Canonical value and publication API](../../engine/cpp/include/vj/component_value_access.hpp)
- [Aggregate projection use](../../engine/cpp/include/vj/component_aggregate_executor.hpp)
- [Canonical flow regression test](../../tests/doctest/engine/canonical_value_flow_test.cpp)

The focused test covers noncopyable evidence, foreign and invalidated borrows,
active alternatives, duplicate type identities, failed publication, overlap,
and reference-root survival through collection. These are component contract
results; they do not establish application-wide performance or language parity.
The old telemetry acquisitions cited by the design are unavailable, so their
CPU attribution is historical only.
