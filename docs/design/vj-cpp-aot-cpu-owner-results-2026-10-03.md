# AOT CPU owner results: historical diagnostic

This report records schema-era startup and code-generation measurements for a
specific October 2026 producer and workload. Its linked replay/acquisition
directory is absent from this checkout, so the response counts, phase medians,
catalog census, and slow-sample attribution cannot be independently verified
here. They are not current CPU ownership or performance evidence.

The current optional profile owner is
`engine/cpp/src/aot_preparation_profile.hpp` and emits schema 5. Retain this
report as a historical measurement record; do not use its tables to rank current
owners or predict a code-generation improvement.
