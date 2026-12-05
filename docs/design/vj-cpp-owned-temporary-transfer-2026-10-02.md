# C++ aggregate ownership transfer

The checked expression CFG tracks fresh owned aggregate SSA values in
`fresh_owned_values_`. An immediate local initialization, module-global
initialization, loop snapshot, or return may consume a tracked value instead of
emitting another aggregate copy. The capability is consumed once, by SSA value
identity. Nullable values and enum records are not consumed through this path.

Fresh values are recorded for record construction/read and array
construction/read/append/extend. Borrowed reads and assignment storage do not
create a fresh-value capability. Assignment returns the original expression
value and retains a separate copy for the destination, preserving isolation
across later mutations.

The implementation is in `engine/cpp/include/vj/checked_expression_cfg.hpp`:
`copy_local_value` consumes eligible values; declaration, global, loop-snapshot,
and return lowering request consumption; assignment uses the copying path.
`tests/doctest/engine/checked_forwarding_calls_test.cpp` explicitly keeps
aggregate parameter entry copying when its separate read-only proof does not
apply. `tests/misc/testArrayLiteralCompositionContract.vj` and
`tests/misc/testParameterRebindContract.vj` cover observable aggregate
independence.

The old five-strategy allocation and performance acquisition is unavailable in
this checkout. Current source establishes the ownership-transfer mechanism;
these tests establish selected semantics, not its allocation reduction or a
current performance benefit.
