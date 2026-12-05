# C++ checked array type identity

`canonical_array_nodes` partitions array nodes by observable element identity,
nullable edge and fixed-length policy, then refines partitions through reverse
element edges. Recursive arrays are handled iteratively. Record identities remain
nominal terminals, so arrays of unrelated record types do not merge.

`CheckedAggregateLayoutPlan` uses these representatives to assign one runtime
layout per canonical array node and retains fixed zero-length arrays distinctly
from dynamic arrays. Owners: `canonical_array_nodes.hpp` and
`checked_aggregate_layouts.hpp`. `aggregate_layout_publication_test.cpp` and
`checked_value_layout_test.cpp` cover the checked layout boundary. The old source
array execution status is stale; this page does not make application performance
claims.
