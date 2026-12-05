# C++ aggregate borrowed reads (2026-10-02)

The old five-strategy performance acquisition is absent from this checkout;
its workload and allocation figures are not independently verifiable here and
are not current qualification.

Checked CFG lowering carries a borrowed receiver only through an eligible
aggregate access chain. The chain admits identifiers, member access, and integer
or identifier indices; the runtime's borrowed array/record reads validate the
aggregate layout and bounds without allocating a wrapper. See
[`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp)
and [`component_aggregate_executor.hpp`](../../engine/cpp/include/vj/component_aggregate_executor.hpp).

[`value_store_test.cpp`](../../engine/cpp/tests/value_store_test.cpp) covers
nested borrowed reads, collection reachability, copy isolation, zero wrapper
allocations, and invalid bounds/layouts. This lower-level runtime fixture does
not establish ordinary source-path or five-strategy performance acceptance.
