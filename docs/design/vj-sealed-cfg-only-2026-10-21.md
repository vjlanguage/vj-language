# Sealed CFG Only

`CheckedExpressionCfg` now accepts only `CheckedTypedBody` lowering. The
former AST-expression `lower` entry and its pointer-set cycle detector were
removed. The pointer set allowed unsealed legacy callers to lower syntax
without stable expression identities, which could not satisfy the checked
program ownership or source-free artifact contract.

Every ordinary lowering call now enters through `lower_function` and carries a
sealed body with indexed expression identities. Cycle detection uses those
stable indices, so it shares the checked body topology and cannot fall back to
AST pointer identity. Historical direct-AST test coverage was retired with the
entry point; sealed-body CFG, source-independence, topology, and artifact tests
remain assertion-active.

Invariants:

* no CFG instruction is produced from an unsealed AST expression;
* each active expression has one checked-body identity and one lifetime;
* malformed or missing sealed identities fail before lowering;
* source destruction cannot affect the lowering input.

Acceptance: the ReleaseSafe component-product suite passed after the API and
test migration. No compatibility selector, source hydration fallback, or
second runtime was added.
