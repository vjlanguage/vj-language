# C++ checked array runtime boundary

Compiler-owned array operations use registered checked layout identities. The
runtime validates operation shape, array owner/layout, index and element type
before returning or publishing a result. Construction, read, write, copy, length,
append, borrowed read and extend share the `ValueStore` owner. Writes and
appends produce updated values; checked lowering commits those through the
receiver Place.

Current operation definitions are in `array_runtime.hpp` and
`aggregate_admission.hpp`; checked source lowering is in
`checked_expression_cfg.hpp`. The earlier copy-on-write wording and statement
that source CFG lowering did not emit array operations are stale. This source map
does not claim application-wide correctness or performance.
