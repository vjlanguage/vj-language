# Checked projected Place lowering

`CheckedExpressionCfg` represents a writable target as a checked mutable local
or global root plus typed record-field and array-index projections. Assignment
and array append lower a projection path and write changed aggregate values
back to the canonical slot. The implementation is in
`engine/cpp/include/vj/checked_expression_cfg.hpp`.

For ordinary assignment, target indices are lowered before the right-hand side;
parent values are loaded afterward and updated from leaf to root. Append lowers
its argument before loading the receiver. Compound assignment and increment
load the projected value before computing the update, so they do not share the
ordinary-assignment reload order. These statements describe source structure;
this page does not establish side-effect or suspension behavior in executed
fixtures.

This producer is not an ownership-SSA representation and retains existing
aggregate wrappers. The dated implementation result is in
`vj-cpp-projected-place-result-2026-10-02.md`; its linked raw acquisition is
absent. Performance, sanitizer, five-configuration, failure-atomicity and
pending-host-suspension claims are therefore not treated as current acceptance.
