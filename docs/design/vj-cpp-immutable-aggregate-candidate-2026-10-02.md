# Immutable aggregate proposal

This is a historical, unselected aggregate-storage proposal. Its allocation
census and performance claims belong to the October 2026 product generation;
the referenced raw acquisition is unavailable.

Current aggregate value ownership is implemented by `ValueStore` and checked
aggregate layout owners. Consult `engine/cpp/src/value_store.cpp`,
`engine/cpp/include/vj/checked_aggregate_layouts.hpp`, and their registered
tests. This proposal does not define current VJ value semantics.
