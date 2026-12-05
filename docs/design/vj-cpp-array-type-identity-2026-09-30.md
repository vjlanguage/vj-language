# C++ checked array type identity

`canonical_array_nodes` groups array nodes by element identity, nullable edge,
and fixed-length policy, then refines groups through reverse element edges.
Record nodes remain nominal terminals. Recursive array graphs are processed by
an explicit work queue. `CheckedAggregateLayoutPlan` assigns one descriptor to
each canonical array representative and maps the other array nodes to it.

Owners: `canonical_array_nodes.hpp` and `checked_aggregate_layouts.hpp`.
`aggregate_layout_publication_test.cpp` covers recursive array binding and
`checked_value_layout_test.cpp` covers runtime value layout construction. The
older source-array execution status and performance evidence are not current
qualification for application behavior.
