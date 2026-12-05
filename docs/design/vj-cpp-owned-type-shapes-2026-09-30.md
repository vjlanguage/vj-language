# C++ checked type graph

`CheckedTypeGraph` owns the type-shape metadata used by checked C++ program
construction. Nodes use integer child and nominal-argument IDs and own their
names, field names, and other shape metadata; they do not retain `Type*` or
`IRType*` pointers. IDs belong to the captured graph and are not portable
artifact identities.

`capture_source` and `capture` publish node IDs before walking child edges, so
recursive shapes can be represented. The source graph is retained by
`CheckedSourceProgram`; aggregate execution layouts are derived separately by
`CheckedAggregateLayoutPlan` and `CheckedValueLayouts`. Capturing a graph records
checked shape information; it does not replace semantic analysis or by itself
admit an operation for execution.

`tests/doctest/engine/checked_type_graph_test.cpp` covers recursive identity,
source mutation after capture, nullable/union/Task edges, nominal metadata,
malformed and unresolved inputs, and graph equivalence. Layout construction and frame-value publication have
separate owners and tests, including
`tests/doctest/engine/checked_value_layout_test.cpp` and
`tests/doctest/engine/component_frame_test.cpp`.

- `engine/cpp/include/vj/checked_type_graph.hpp`
- `engine/cpp/include/vj/checked_source_program.hpp`
- `engine/cpp/include/vj/checked_value_layout.hpp`
- `engine/cpp/include/vj/component_value_access.hpp`
