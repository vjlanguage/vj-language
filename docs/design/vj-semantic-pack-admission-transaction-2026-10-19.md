# Semantic pack admission transaction

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`module_semantic_pack_load_for_entry` decodes into an unpublished `SemanticPackOwner`, which owns a separate arena, hydrated modules, and body stores. It validates source/manifest and aggregate identity, dependency generations, and canonical collisions before publication. `module_loader_publish_semantic_pack` prepares the replacement cache map and module list, then transfers the owner and exchanges cache pointers after fallible work is complete.

`full_semantic_pack_rejection_preserves_loader_storage` and `full_semantic_pack_reloads_preserve_canonical_generations` cover rejection snapshots, retry, and canonical owner reuse in `tests/doctest/engine/component_product_session_test.cpp`. The `test-component-product` target in `build/runtime.zig` includes these cases. The rejection fixture compares cache membership and storage identity, arena blocks, retained owners, and `TypeContext` state across repeated failures.

The document's October raw acquisition directory is absent. Its reported 3,029-byte rejected-attempt growth is historical and does not describe the current owner. This review does not establish performance qualification or the broader source/provider/program/AOT matrix.
