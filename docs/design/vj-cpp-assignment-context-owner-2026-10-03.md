# C++ assignment context ownership

Simple assignment checks its target first and supplies the target type as context
for the right-hand expression. The assignment owns any final storage conversion
while preserving the expression's RHS result. Coalescing expressions infer their
own completion; an enclosing assignment does not replace the coalesce inner type.
See `ExpectedConversionOwner`, `type_check_expr_with_expected`, and
`type_check_assignment` in `src/semantic/type_checker.cpp`.

The same expected-expression owner also distinguishes enclosing-use conversion
for match arms. The old telemetry failure and rejected-candidate chronology are
historical; current source confirms the ownership boundary, but this page does
not claim complete executable numeric parity or workload performance.
