# C++ Assignment Context Ownership

Status: design selected after an ordinary-source correctness failure; performance impact unknown.

## Evidence and root cause

The telemetry application passes complete static checking but fails executable type capture with Unknown. A minimal typed initializer succeeds; assigning [] to a known [int] fails. The assignment checker independently synthesizes the RHS before applying compatibility. Empty arrays therefore retain [unknown], although their storage target supplies an exact element type. Ignoring Unknown in the backend would violate the checked-program contract.

## Mature mechanism

Rust treats the assigned operand as a coercion site and propagates expectations into array literals. References: [Rust Reference](https://doc.rust-lang.org/reference/type-coercions.html) and [rustc expression checking](https://doc.rust-lang.org/nightly/nightly-rustc/src/rustc_hir_typeck/expr.rs.html). VJ can reuse directional checking while retaining its own assignment-result semantics. This does not select Rust as implementation language.

## Boundary and invariants

The semantic owner checks the Place first and supplies its exact type to the simple-assignment RHS. Context resolves literals, including nested arrays, and contextual lambdas. Mutability and compatibility remain checked at the semantic owner. Compound assignments retain their existing checking policy. The backend continues to reject unresolved runtime layouts.

VJ assignment returns the RHS value before its storage conversion. Consequently the outermost contextual conversion belongs to assignment storage, not the RHS expression. Grouping propagates this ownership; conversions inside array elements and function bodies remain owned by those expressions. Coalesce synthesizes its own completion from its operands; storage context does not replace its optional inner type. Narrowed reads retain their own conversion evidence. No runtime branch, alternate product path or benchmark special case is introduced. The checked AST owns conversion records in its existing compilation arena; lifetime, task scheduler and collector are unchanged.

## Acceptance and migration

Retain the rejected generation. Implement one conversion-owner parameter on internal expected-expression checking; simple assignment selects storage ownership. Verify local, global, field, indexed and nested/grouped arrays, numeric and optional assignment results, contextual lambdas, mutation rejection and element-type rejection through ordinary source commands on all five products. Rebuild immutable products and rerun existing source gates before the unchanged telemetry application. Full corpus qualification precedes any admitted performance. This fix removes a measurement blocker; no speedup is claimed without equivalent evidence.

The first candidate was rejected after review and ordinary-source reproduction exposed a coalesce completion regression. Floating-point executable lowering is incomplete; the numeric contract is checked in an uncalled body, with no numeric runtime-parity claim. The accepted candidate must qualify optional coalesce with both present and absent inputs at runtime.

Review also reproduced a match regression against the unchanged predecessor: target conversion on each arm disagreed with the synthesized match result. The semantic match owner now uses expected types as inference hints, joins raw arm completions, and only then records arm-to-join conversions. The enclosing use separately converts the completed match. This is a shared coercion-site rule for assignments, grouping and matches; executable lowering stays strict. Runtime gates include assignment, declaration and nested-array match contexts.
