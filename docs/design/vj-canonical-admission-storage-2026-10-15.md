# Checked function admission storage map

`CheckedSourceProgram` retains canonical `owned_` tables, admitted `FunctionRows`, admitted type facts, and per-function scalar storage rows. `publish_tables_internal` constructs and retains the admitted rows; optimized publication reuses those rows with the canonical table clone. The source owner is `engine/cpp/include/vj/checked_source_program.hpp`.

The October proposal to retain only compact scalar facts was not the final implementation: `AdmittedFunctionRows` aliases `FunctionRows` in the current source. The registered `compact_storage_extraction_is_transactional` fixture covers transactional storage extraction and allocation failure, not removal of the admitted function rows. No memory or startup improvement is established by this page.
