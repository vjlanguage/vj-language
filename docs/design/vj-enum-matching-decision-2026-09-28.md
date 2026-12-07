# Enum Matching Decision

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This September 2026 decision established nominal enum matching with exhaustive
coverage and arm-local payload bindings. Its initial list of unsupported
patterns and migration steps is historical; the language now supports guarded,
nested, struct, range, and OR patterns as well.

Current owners:

- Rust parser and body checker: [syntax.rs](../../engine/rust/src/syntax.rs),
  [body_analysis.rs](../../engine/rust/src/body_analysis.rs).
- C++ product semantic checking and lowering:
  [type_checker.cpp](../../src/semantic/type_checker.cpp),
  [ir_builder.cpp](../../src/ir/ir_builder.cpp).
- Rust enum-match dispatch: [execution.rs](../../engine/rust/src/execution.rs).
- Example fixtures: [testPatternRuntimeContract.vj](../../tests/bugs/testPatternRuntimeContract.vj),
  [testMatchExhaustivenessContract.vj](../../tests/misc/testMatchExhaustivenessContract.vj),
  [testCrossModuleNestedGenericEnumJsonPayloadContract.vj](../../tests/misc/testCrossModuleNestedGenericEnumJsonPayloadContract.vj).

The Rust body checker validates declaration identity, duplicate variants,
payload arity, and wildcard coverage. Runtime dispatch checks enum identity and
payload shape before selecting a variant or wildcard target. The C++ IR builder
limits match-binding slot reuse to the owning scope. These source boundaries do
not establish complete Rust/C++ parity or whole-application JSON acceptance.

The decision rationale remains: closed nominal enums need explicit coverage
and typed payload access so recursive values such as `JsonValue` can be
constructed and inspected without erasing the enum to `any`.
