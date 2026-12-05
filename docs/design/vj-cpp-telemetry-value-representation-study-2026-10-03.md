# C++ JSON value representation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

`JsonValueHost` binds the checked recursive `JsonValue` enum and `JsonField`
record to a `ValueStore` owner in
[`json_value_host.hpp`](../../engine/cpp/include/vj/json_value_host.hpp).
[`json_value_host.cpp`](../../engine/cpp/src/json_value_host.cpp) parses strict
JSON with yyjson and recursively materializes tagged values. Arrays use typed
array storage. Objects use ordered arrays of key/value `JsonField` records, so
duplicate keys and input order are preserved. Construction rejects nesting
beyond 512 and publishes the output only after decoding succeeds.

Focused tests cover recursive values, parse/allocation failure, Unicode string
escapes, number formatting, and duplicate keys. Their isolated build targets are
registered in [`build/tests/doctest.zig`](../../build/tests/doctest.zig):
`test-doctest-json-value-host`, `test-doctest-json-duplicate-keys`,
`test-doctest-json-string-encoding`, `test-doctest-json-parse-errors`, and
`test-doctest-json-integer-range`.

A direct typed decoder or a more compact enum representation is a possible
shared value-boundary design. It must preserve checked schema admission,
object order and duplicate keys; no performance gain is established here.
The October telemetry profile, allocation census, independent model and
corrected observer acquisitions cited by the former study are absent from this
checkout. Its measurements and workload ratios are not current evidence.
