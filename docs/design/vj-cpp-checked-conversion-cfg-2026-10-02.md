# Checked conversion lowering

The semantic checker records accepted use-site conversions as linked
`ASTCheckedConversion` values containing kind, source/target types, optional
storage binding, and prior conversion. Assignment storage conversion is stored
separately. Direct CFG lowering consumes the recorded chain, checks source and
canonical storage identities, and emits only supported operations; unresolved
or unsupported representations fail CFG construction. The representation is
owned by the checking session and cloned source must be checked again.

Owners: `include/vj/ast.hpp` (`ASTCheckedConversion`),
`src/semantic/type_checker.cpp` (`type_checker_record_conversion`), and
`engine/cpp/include/vj/checked_expression_cfg.hpp` (`convert_checked_value`).
The conversion chain has a 64-record limit at lowering.

The old document reported five-product correctness and performance results, but
the referenced evidence directory is absent from this checkout. Those values do
not establish current product qualification or performance. The focused IR test
`test_direct_indirect_host_calls` only verifies that a contextual lambda result
does not retain an unknown conversion target and that invalid host identity is
rejected; it is not broad conversion coverage.
