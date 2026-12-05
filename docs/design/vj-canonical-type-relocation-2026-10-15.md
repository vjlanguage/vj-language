# Canonical type identity relocation

`CheckedTypeGraph::identity` maps a valid node to its canonical representative
word; `canonical_node` rejects zero, out-of-range words and raw alias nodes.
Both operations are allocation-free and `noexcept` in
`engine/cpp/include/vj/checked_type_graph.hpp`.

The graph computes identities from its representative table rather than
maintaining a second reverse index. The registered checked-type graph fixtures
cover aliases, invalid words, graph copies, cycles and representative merges in
`tests/doctest/engine/component_product_session_test.cpp` (canonical-node
regression) and `tests/doctest/engine/checked_type_graph_test.cpp`.

This identity boundary does not implement package canonicalization. The older
Blog startup comparison and whole-product performance claims are not reproduced
by these semantic fixtures.
