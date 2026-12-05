# Direct first-tier code memory

<!-- VJ-DOC-SCOPE: historical implementation record; reviewed 2026-12-06 -->

The C++ component runtime currently owns executable allocations through
[`DirectCodeMemory`](../../engine/cpp/src/direct_code_memory.hpp) and its
implementation in
[`direct_code_memory.cpp`](../../engine/cpp/src/direct_code_memory.cpp). The
focused low-level regression module is
[`direct_code_memory_test.cpp`](../../tests/doctest/engine/direct_code_memory_test.cpp).

The former proposal, migration sequence, and dated qualification totals are
historical. Their cited performance acquisitions are absent from this checkout,
so they do not establish current product or workload acceptance. Current product
routing is maintained in the [architecture map](vj-current-architecture-2026-11-09.md).
