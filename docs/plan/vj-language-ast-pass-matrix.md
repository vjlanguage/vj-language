# VJ AST Pass Capability Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Synchronized 2026-07-13:** The authoritative grammar audit is complete
> through `VJLANG-GRAMMAR-043`. This matrix is supporting evidence only. The
> lifecycle gate now covers direct clone/compare/visitor dispatch, formatter,
> visualizer, semantic type, IR, bytecode, VM/native lowering, and a mutation
> probe that proves removing a required case fails CI.

This matrix is enforced by `scripts/checks/language/check_vj_ast_pass_matrix.py`. The script
extracts the active expression, statement, declaration, pattern, and semantic
type enums from the public AST/type headers and rejects any enum member that is
not explicitly classified in the matrix source.

The pass owners are deliberately named here so a new AST kind cannot silently
stop at parsing. Every row must be reviewed across these owners:

| Family | Required pass owners |
| --- | --- |
| Expressions | clone, compare, visitor, formatter, visualizer, resolver, type, macro, comptime, IR, bytecode, VM, native |
| Statements | clone, compare, visitor, formatter, visualizer, resolver, type, macro, comptime, IR, bytecode, VM, native |
| Declarations | clone, compare, visitor, formatter, visualizer, resolver, type, macro, comptime, IR, bytecode, VM, native |
| Patterns | clone, compare, visitor, formatter, visualizer, resolver, type, macro, comptime, IR, bytecode, VM, native |
| Semantic types | resolver, type, IR, bytecode, VM, native |

The current executable inventory contains 91 AST/type enum kinds. A pass may classify a
kind as `compile-time-only` only when that decision is documented in the owner
and enforced before IR generation; it may not disappear through a default
switch branch or an implicit `any` value.

The current gate reports 91 classified kinds, 15 direct lifecycle case owners,
and 1 semantic-type case owner. VM/native ownership is checked through explicit
IR/opcode contracts and registered product-path tests.

Run the gate with:

```bash
python3 scripts/checks/language/check_vj_ast_pass_matrix.py
```
