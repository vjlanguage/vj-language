# Runtime literal ownership

`ComponentLiteralPool` in `engine/cpp/include/vj/component_literal_pool.hpp`
materializes each admitted String literal once per component runtime, roots it
for the runtime lifetime and reuses it by program/function/literal identity.
Runtime-created Strings remain separate heap values.

The registered `runtime_literals_share_program_identity_and_remain_rooted`
fixture in `tests/doctest/engine/component_product_session_test.cpp` covers
sharing across functions and relocated type graphs, GC retention, invalid
identities and allocation-failure recovery. Literal materialization occurs
on first load and the resulting entry remains rooted until runtime retirement.
Unused literals therefore incur no materialization allocation.

The linked paired-performance comparison is absent from this checkout. No
CPU, startup or memory improvement is asserted here.
