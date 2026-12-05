# Checked source type graph capture

<!-- VJ-DOC-SCOPE: current source boundary; reviewed 2026-12-05 -->

`CheckedTypeGraph::capture_source` captures source types into graph-owned IDs,
preserving nullable aliases, recursive structure, and rejection of unresolved
or invalid cycles. `CheckedSourceConstruction` uses this graph while building
the checked source program. The graph is capture-local; it is not a persistent
cross-run cache.

Owners and probes:

- [Type graph capture](../../engine/cpp/include/vj/checked_type_graph.hpp)
- [Checked source construction](../../engine/cpp/include/vj/checked_source_construction.hpp)
- [Checked type graph tests](../../tests/doctest/engine/checked_type_graph_test.cpp)

The October public-read measurements and five-policy acquisition files cited
by the former report are unavailable here. Keep those numbers as attributed
historical results in the performance ledger; they do not establish current
startup or throughput effects.
