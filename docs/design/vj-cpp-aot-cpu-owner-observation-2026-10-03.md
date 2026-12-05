# AOT preparation CPU observation

`AotPreparationProfile` is an opt-in diagnostic. It records wall and owner-thread
CPU intervals, catalog counts, and inclusive phase durations in schema 5. Its
phase enum covers body materialization, root preparation, owner creation, catalog
compilation, source binding, entry publication, IR construction, module
verification, target setup, object generation/loading, native emission and code
memory admission. Parent and child intervals overlap; do not add them.

The profile rejects cross-thread scopes and invalid/decreasing clocks. The
registered `aot_preparation_profile_test.cpp` checks disabled output, schema and
phase fields, positive clocks, and cross-thread rejection. Historical schema 4
requirements and the old product-gate counts no longer describe this owner.
