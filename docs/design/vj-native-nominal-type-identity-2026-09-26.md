# Nominal type identity in checked graphs

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical reference.

Current checked type graphs assign canonical identities to nominal declarations
using declaration provenance and applied arguments. Admission requires bounded
nominal declaration identity, name, defining module, and declaration offset;
independent declarations with the same display name remain distinct. See
[`CheckedTypeGraph`](../../engine/cpp/include/vj/checked_type_graph.hpp) and the
[checked type graph fixtures](../../tests/doctest/engine/checked_type_graph_test.cpp).

The former native `Response` identity failure and graph-reference migration plan
below describe a 2026-09-26 implementation checkpoint. They are not current
native parity or product acceptance evidence.
