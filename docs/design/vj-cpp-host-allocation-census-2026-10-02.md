# C++ host allocation census

This is a historical diagnostic record from 2026-10-02. It counted
`ValueStore::allocation_count` deltas in a scoped typed-slot/AOT workload; those
counts were not bytes, total C++ allocations, CPU cost, or current product
behavior.

The census implementation and its retained acquisition files are absent from
the current source tree. The original record's replacement proposals and
allocation totals are not current design guidance or verified product claims.
