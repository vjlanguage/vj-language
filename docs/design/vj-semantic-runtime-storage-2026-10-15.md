# Semantic function and storage ownership

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

Storage placement does not define semantic function identity. The linker
consumes explicit identity rows, maps storage-local slots into the linked
program, and retains source/compiler provenance for deferred body lowering.
Current wire identities are checked in source: the artifact envelope is
version 23 and the linked-program codec is VJLK10. Earlier design text naming
VSO1, VPO4, VJLK6, or envelope version 15 is obsolete.

| Boundary | Owner | Source |
| --- | --- | --- |
| Semantic function identities and retained source provenance | `CheckedSourceProgram` | [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp), [`checked_source_construction.hpp`](../../engine/cpp/include/vj/checked_source_construction.hpp) |
| Table linking and storage/type relocation | `CheckedProgramTablesLinker` | [`checked_program_tables_linker.hpp`](../../engine/cpp/include/vj/checked_program_tables_linker.hpp) |
| Linked identity transport | `CheckedLinkedProgramCodec` (VJLK10) | [`checked_linked_program_codec.hpp`](../../engine/cpp/include/vj/checked_linked_program_codec.hpp) |
| Artifact envelope | `checked_artifact_format::version` (23) | [`checked_artifact_format.hpp`](../../include/vj/checked_artifact_format.hpp), [`checked_program_artifact.hpp`](../../engine/cpp/include/vj/checked_program_artifact.hpp) |

Focused probes in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
cover multi-package identities and slot permutation, complete storage sharing
and conflict rejection, initializer ownership, nested compiler provenance,
artifact owner sections, and semantic facts owned by deferred bodies:
`function_values_link_beyond_two_packages`,
`single_package_permuted_slots_keep_signatures`,
`complete_storage_units_share_data_and_reject_conflicts`,
`storage_module_graph_selects_initializers_with_real_unit_authority`,
`nested_checked_source_reaches_compiler_owner`,
`artifact_requires_complete_owner_section_prefix`, and
`semantic_fact_storage_is_body_owned`.

These probes establish scoped linker and artifact behavior. Full Blog/Express
replacement, external export identity, global variable IDs, and performance
acceptance remain separate. Historical acquisition narrative and the retired
migration checklist are not runtime instructions.
