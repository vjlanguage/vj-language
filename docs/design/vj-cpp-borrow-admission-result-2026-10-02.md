# C++ aggregate borrow admission result

After ordinary CFG type and dominance checks,
`checked_cfg_admission.hpp` calls `validate_aggregate_borrows`. The current
validator admits mutable record/array projection handles only as same-block,
same-epoch receivers of supported aggregate operations. Calls, stores,
unsupported operations, control-flow edges, suspension, and returning the
borrowed handle are rejected. This is a conservative admission check, not a
general Copy/Move/Borrow verifier.

The implementation is
`engine/cpp/include/vj/aggregate_borrow_admission.hpp`. Its maintained tests
are the two cases in
`tests/doctest/engine/aggregate_admission_boundary_test.cpp`, covering accepted
local reads and owned copies plus escape, barrier, edge, and return rejection.
They establish those helper-level cases; they do not prove every product
producer, execution tier, or language path reaches this validator.

The former five-configuration test counts, application workload checks,
sanitizer results, and VJ/Node tables depend on the absent
`cpp-borrow-admission-2026-10-02` evidence and performance directories. Those
claims are removed. No current performance effect or full-language admission
coverage is established here.
