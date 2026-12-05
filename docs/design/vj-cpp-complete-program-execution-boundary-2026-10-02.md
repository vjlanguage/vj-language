# C++ program execution coverage audit (2026-10-02)

This page records a dated admission and performance investigation. Its measured
coverage tables, sample counts, product identities, and reproduction prefix
depend on `docs/plan/evidence/cpp-aot-coverage-audit-2026-10-02-*`, which is not
present in this checkout. They are not current acceptance evidence.

The former proposal describes gaps from the pre-component execution owner.
Current ordinary product routing is summarized in the
[current architecture map](vj-current-architecture-2026-11-09.md): a checked
component runs through `ComponentProductSession`, with admitted native images
and typed-slot execution. The current source owners are
`engine/cpp/include/vj/checked_component_program.hpp`,
`engine/cpp/include/vj/component_product_session.hpp`, and the scheduler/runtime
headers under `engine/cpp/include/vj`. Maintained coverage includes
`tests/doctest/engine/component_product_session_test.cpp`, including async,
capture, global, initialization, and artifact cases.

Those owners and tests do not establish complete AOT coverage or application
parity. Re-review current source and retained workload evidence before using
the 2026 gap list to choose work or make a performance claim.
