# Initializer authority in checked artifacts

Artifact23 transports the checked module initialization graph through complete
unit capture, root linked metadata, and source-free restore. This documents the
C++ checked-artifact path; it does not qualify ordinary source initialization,
Rust parity, or application workloads.

## Owners

- `checked_module_initialization.hpp` admits exact module owners, ordered
  dependencies, and initializer ownership, then derives the schedule for an
  exact launch root.
- `checked_module_initialization_codec.hpp` encodes the bounded VJIG1 graph.
- `checked_storage_unit_catalog_codec.hpp` carries the graph and complete units
  in VCU4; initializer ownership is derived from the units.
- `checked_linked_program_codec.hpp` carries the VJLK10 root projection and
  requires the catalog-derived binding to match it.
- `checked_program_artifact.hpp` publishes the EXI2 execution image and restores
  the catalog before admitting linked root metadata. Artifact version 23 binds
  the VCU4 and VJLK10 formats.

## Verified fixture boundary

`tests/doctest/engine/component_product_session_test.cpp` covers VJIG1 graph
admission and malformed/truncated records; VCU4/VJLK10/artifact23 baseline,
optimized, and AOT roundtrips; exact root/catalog agreement; body-free modules;
dormant initializer retention; consumer and factory roots; and allocation
failure recovery. The fixture checks consumer results 101 and 102, terminal
factory initialization failure, and byte-identical artifact re-encoding.

These component fixtures do not establish ordinary-source provider ordering,
Node equivalence, portability, performance, or release qualification.
