# C++ checked source startup ownership

The ordinary source path in `src/main.cpp` performs frontend checking, compiles
the checked source publication, prepares its component, then runs the product.
`CheckedSourceProgram::lower_impl` collects concrete execution instances,
retains checked body/type discovery and canonical type maps, and publishes named
source functions with lazy CFG bodies. A function body is materialized by the
source-owned deferred provider when execution crosses its boundary. Global
initializer CFGs are built during source publication. Complete semantic checking
precedes this lowering path.

Owners: `engine/cpp/include/vj/checked_source_program.hpp` (`lower_impl`,
lazy function publication, deferred body provider), `cpp_product_compile.cpp`,
and `src/main.cpp`.

The registered fixtures `generated_lowering_types_survive_source_publication`
and `generic_lazy_lambda_environment_prefix` exercise lazy publication and
materialization-related type ownership. They do not measure startup or establish
whole-product performance.

The October diagnostic values, source-vs-Node checkpoint and repeated-work
hypotheses in the former report depend on acquisition files absent from this
checkout. They are removed as current guidance. No present performance
conclusion is claimed by this owner map.
