# Semantic body fact ownership

`CheckedBodySummary` owns shared checked fact storage for one semantic body. Rechecking replaces that owner's storage; typed-body sealing consumes its fact span. Current owners: [`include/vj/checked_body_fact.hpp`](../../include/vj/checked_body_fact.hpp), `src/semantic/type_checker.cpp`, and [`include/vj/checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp).

The 2026-10-14 migration sequence, diagnostic measurements, and scalar-conversion incident are historical. The latter is represented by current CFG admission and conversion tests; no performance benefit is claimed here.
