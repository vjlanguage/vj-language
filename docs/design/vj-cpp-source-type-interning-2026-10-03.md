# Checked source type graph capture

<!-- VJ-DOC-SCOPE: current source boundary; reviewed 2026-12-05 -->

`CheckedTypeGraph::capture_source` captures source types into graph-owned IDs.
It preserves nullable aliases and recursive structure, and rejects unresolved
aliases and invalid cycles. `CheckedSourceConstruction` uses the graph while
building a checked source program. The graph and its IDs belong to one capture;
they are not a persistent cross-run cache.

Owners and probe:

- [Type graph capture](../../engine/cpp/include/vj/checked_type_graph.hpp)
- [Checked source construction](../../engine/cpp/include/vj/checked_source_construction.hpp)
- [Checked type graph tests](../../tests/doctest/engine/checked_type_graph_test.cpp)

The cited October public-read measurements and five-policy acquisition files
are unavailable in this checkout. They remain historical results in the
performance ledger and do not establish current startup or throughput effects.
