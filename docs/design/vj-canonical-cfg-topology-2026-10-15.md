# Checked CFG topology owner map

`CheckedCfgTopology` in `engine/cpp/include/vj/checked_cfg_topology.hpp` validates entry/targets and builds dense positions plus predecessor/successor views for a checked function. Dominance and related analyses consume the snapshot rather than reconstructing separate edge maps. Stale body/topology pairs are rejected.

`canonical_cfg_topology_preserves_structural_and_dominance_contracts` in `tests/doctest/engine/component_product_session_test.cpp` compares against a reachability/dominance oracle and covers malformed and stale graphs, duplicate edges, suspension, PHI behavior, and allocation failure. This fixture establishes the scoped CFG contract, not general application or performance acceptance.
