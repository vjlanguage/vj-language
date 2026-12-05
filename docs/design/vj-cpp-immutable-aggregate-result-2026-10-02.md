# C++ aggregate value ownership

The current C++ component runtime has distinct owners for arrays and records.
`ComponentHeap::Array` stores arrays in shared 64-element chunks; ordinary
updates create a changed chunk/index version. A compiler-certified local append
may replace its source slot in place after shape, ownership and reference checks
succeed. This optimization is restricted to the admitted local-append path.

Record values are stored in typed frame slots. `ComponentValueAccess` builds or
updates a record in staging storage, validates field shapes and references, then
publishes the destination. `ComponentAggregateExecutor` routes checked array and
record operations to these owners. These details do not imply one universal
immutable wrapper policy for all aggregate kinds.

Owners: `engine/cpp/include/vj/component_heap.hpp` (`Array`,
`make_array_update_impl`); `component_value_access.hpp`
(`publish_record_build`, `publish_record_update`); and
`component_aggregate_executor.hpp`.

The old result describes five-product correctness and performance cohorts, but
its cited evidence directory is absent here. `tests/doctest/engine/immutable_aggregate_test.cpp`
tests the separate `ValueStore` API; it does not qualify `ComponentHeap` or the
C++ product. No performance or whole-product mutation qualification is claimed
by this source map.
