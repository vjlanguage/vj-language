# Complete checked storage units

`CheckedStorageUnit` is immutable construction data. It retains checked tables,
ordered function identities, logical references and bounded wire data.
`CheckedStorageUnit::link` resolves the selected units and rejects conflicting,
partial or unowned storage before publication; execution still requires the
existing complete checked-program admission.

The registered `complete_storage_units_share_data_and_reject_conflicts` test
exercises shared globals, initializers, captures, literals, target-local
signatures, ownership lifetimes and generation/reference conflicts, then runs
linked and optimized programs. The 2026 acceptance paragraph that called
ordinary artifact capture/restoration pending is stale. This source/test map does
not claim package-wide acceptance or workload qualification.
