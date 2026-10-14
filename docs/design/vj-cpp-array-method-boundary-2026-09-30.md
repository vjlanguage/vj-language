# Array methods and checked mutation ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for checked append calls on dynamic arrays; final strategy validation is recorded separately. Complete application execution and performance remain incomplete.

## Confirmed application requirement

`vjblog/src/api/httpPolicies.vj` uses `headers.append(header)` inside loops and appends newly constructed headers. The initial ordinary C++ product rejected an equivalent two-append source fixture during semantic checking with `Cannot access member of non-struct type`. No checked CFG or runtime append operation is reached. Evidence: `docs/plan/evidence/cpp-array-append-language-gap-2026-09-30.json`.

An existing `IR_ARRAY_PUSH` operation is used by string accumulation lowering. A generic library `_array_push` declaration and the array runtime Append helper also exist, but none establishes the checked source member-call contract. Routing by source method name alone would bypass type and mutation ownership checks.

## Required ownership

The semantic checker owns intrinsic array method resolution. Append accepts one value of the checked element type and returns Void. It requires a mutable receiver lvalue, rejects readonly fields along its access path, and rejects fixed extents before any user-visible effect. The same lvalue validator must serve assignments and mutating intrinsic methods so their ownership rules cannot diverge.

The checked IR builder evaluates receiver and argument once, in source order, and emits an explicit checked append operation. It must not resolve an untrusted source-name runtime function or erase the element type into Any. Unimplemented first-class bound methods must be rejected explicitly rather than converted into a fake function declaration.

C++ CFG lowering maps append to the private array runtime owner and commits changed nested aggregate headers through the existing shared parent writeback owner. All five execution strategies must execute the same semantic operation. A failed fixed-extent or element-type check must not publish a changed array.

## Acceptance

Ordinary source tests must cover empty typed arrays, multiple appends, records as elements, nested record/array receivers, detached copy isolation, parameter isolation, argument side-effect order, wrong arity, incompatible elements, immutable roots, readonly fields and fixed arrays. Full static checking must reject invalid unused bodies before main. The real header construction path must then execute through ordinary product entry points.

This design replaces missing source semantics; it does not establish complete HTTP application coverage or application performance. Rust remains untouched.

## Implementation findings

The shared mutation validator now checks every readonly field and overloaded index ancestor before root binding mutability. Append emits `IR_ARRAY_APPEND`, distinct from the value-returning internal accumulation `IR_ARRAY_PUSH`. C++ lowering sends the Void operation to the private array helper and uses the shared parent writeback owner.

Negative tests exposed inherited ordinary-run semantic body deferral. The selected C++ path now disables both analyzer and module-loader deferral and excludes legacy auto-enabling. Invalid unused local and imported bodies are tested before IR generation. The previous mutation fixture illegally modified an immutable formal parameter; it now uses an explicit mutable local copy. Its old successful run did not prove full static correctness.

Standard-library root detection recognizes the two currently installed resource sets (`io/string` and `math/string`); tests independently create each set. This is filesystem resource validation, not a second execution engine.

Final evidence: `docs/plan/evidence/cpp-source-array-append-2026-09-30.json`. First-pass failures are retained separately. First-class bound array methods, general array methods, slice execution, full asynchronous HTTP coverage and equivalent application performance remain incomplete. Allocation-failure branches were reviewed but not fault-injected in this increment.
