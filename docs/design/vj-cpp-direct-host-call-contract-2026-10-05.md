# Direct host call ownership redesign

Status: implemented in the C++ producers, shared admission, liveness and execution owners; Native source and short real-workload correctness verified. Five-strategy, artifact and performance acceptance remain open.

## Evidence and problem

The shared required-type gate passes the 20 focused source catalogue invocations but rejects the Native ordinary `nominalEntry.vj` product at function 3, SSA value 34. Evidence is retained at `docs/plan/evidence/cpp-required-types-product-cases-2026-10-05/`. A producer-detail acquisition is required to identify the specific operation. Existing lowerer code makes the following architecture relevant: `aggregate_call` constructs HostFunctionId before direct CallHost for optional, variant and integer operations. Named compiler hosts have captured source function signatures; generated helper dispatch tokens do not.

These direct calls already encode module, operation and completion metadata. Current numeric admission, dominance/liveness and runtime/code generators additionally require a matching callable SSA token. That duplication makes an internal dispatch identity look like a source-language function value. Simply exempting tokens from completeness, guessing Any/function signatures, or allowing unknown results would retain the conflicting contract.

## Mature mechanism and applicability

[V8 Ignition CallRuntime and InvokeIntrinsic](https://github.com/v8/v8/blob/main/src/interpreter/interpreter-generator.cc) encode a runtime/intrinsic ID and argument registers; general JS call handlers read callable values. The distinction provides a model for separating statically identified runtime operations from first-class language functions. VJ would retain its own exact argument/completion, host membership, error, ownership and task contracts. No V8 bytecode layout, JavaScript semantic rule or performance result is adopted.

The proposed change applies uniformly to direct CallHost operations, including named compiler hosts. It is not an optional/variant-specific bypass. HostFunctionId remains a real typed callable value when source code takes a host function as a value; CallIndirect continues to consume and authenticate that value.

## Contract

- Direct CallHost selects a known module/operation through instruction metadata. Its left field is reserved zero, not an SSA use.
- Validate host membership, arity, argument storage, exact source-host signatures or intrinsic child constraints, completion identity, effect/task semantics and resource lifetime before publication.
- No internal dispatch token or synthetic source function signature is emitted for a direct call.
- Runtime host binding uses the admitted instruction identity and the canonical instance's callback contract. It does not load a redundant function value from a slot.
- First-class host functions retain HostFunctionId, exact function identity and CallIndirect behavior. Dynamic callee evaluation and its source-visible effects remain required.
- Argument evaluation order and error propagation remain unchanged. Removed identity instructions have no source-visible effect or resource ownership.
- All strategies consume the same contract. No legacy target-slot mode or alternate execution selector remains.
- Bump persisted checked-table semantic wire version when changing target-field interpretation; reject older transport rather than silently reinterpreting it. Full artifact compatibility/envelope work remains separate.

## Implementation ownership

| Owner | Required change |
| --- | --- |
| checked_expression_cfg.hpp | Emit direct host metadata/arguments without an identity SSA producer; preserve function-value expressions |
| cpp_checked_scalar_lowering.cpp | Apply the same direct-call contract to the still-supported checked CFG producer; no permanent translation shim |
| cpp_scalar_cfg_abi.h, checked_program_tables_codec.hpp | Document reserved target field and update wire semantic version |
| checked_cfg_admission.hpp, checked_cfg_program_admission.hpp | Validate reserved field and admitted host metadata; remove direct host target-slot matching |
| checked_cfg_dominance.hpp, aggregate_borrow_admission.hpp | Classify only actual operands as value uses |
| cfg_safepoints.cpp, typed_slot_interpreter.cpp | Correct liveness/root sets; execute by admitted host identity |
| native_codegen_program.cpp, native_codegen_scalar.cpp | Remove direct host target slot checks/loads; retain callback/context validation |
| direct_continuation_emitter.cpp, strategy_call_executor.cpp | Verify direct continuation host boundaries use instruction identity consistently |
| trace_jit.cpp | Authenticate direct host metadata, not function-slot feedback; preserve indirect call guards |
| C++ tests and source regressions | Replace obsolete direct target fixtures and preserve real first-class callable regressions |

Known files and text search are authoritative. CodeGraph currently returns historical evidence snapshots for these symbols and is insufficient to establish current ownership.

## Migration and acceptance

1. Authenticate the failing producer and retain the strict failing generation.
2. Change the opcode contract, producers, admission and execution owners together; do not relax completeness to keep the old representation working.
3. Add direct calls with no callable SSA definition, reserved-field rejection, unknown host and bad argument/completion rejection, plus unchanged first-class host callback execution.
4. Run required scalar/frontend, liveness/root, interpreter/native/continuation/trace gates. Retain all failures and review cross-strategy semantics.
5. Build each of the five C++ flags and run ordinary source language fixtures plus full read/persisted-write response contracts.
6. Only after correctness passes, acquire a fresh equivalent five-strategy Node comparison. Report absolute startup/throughput/p95/CPU/memory, variation and failing samples. Do not attribute prior generation metrics to this contract.

The intended immediate result is correct shared product admission, not an estimated speedup. Removing extra identity instructions may reduce slots, root bookkeeping and target checks; its actual contribution to startup and request CPU must be measured. Existing source performance success keeps Rust fallback disabled.

## Product disposition

Core checked-call representation and runtime execution boundary. It improves backend/automation correctness and gives agents an explicit direct-versus-first-class ownership contract. Complexity spans producers, validation, liveness and five execution strategies, but removes a duplicate dispatch representation instead of adding a wrapper or feature. Standard-library redesign remains deferred until engine product integration is complete.

## Authenticated producer and selected direction

`docs/plan/evidence/cpp-required-types-producer-retry-1-2026-10-05/` confirms opcode 14, module 12, operation 1: HostFunctionId for variant Construct at function 3/SSA 34. Frontend and Native product builds passed; the ordinary source product failed the required-type gate. Source inputs and Rust/Cargo hashes were stable and all groups retired. The duplicate direct-call target representation is now an authenticated product integration defect. Select the uniform direct host-call redesign above for implementation; it remains unimplemented and has no measured performance benefit. This does not establish the cause of any earlier Node performance ratio.

## Integration verification and remaining gates

`cpp-direct-host-call-product-retry-1-2026-10-05` passed the frontend regression (20 complete source admissions) and all 12 ordinary Native source positive/negative cases. The previously rejected imported nominal entry now passes. This evidence establishes source-path recovery for those cases, not full product integration.

The first authenticated HTTP workload attempt rejected an integer helper completion contract before readiness. Both producers and the product callback use `VJ_CPP_SCALAR_INT` (1); shared admission incorrectly required zero. The validator now requires the existing identity, with a negative zero case and a zero-argument product-entry division/remainder regression that passes through composed admission before instance binding. Fresh workload qualification remains required.

Read-only C++ review found no stale direct CallHost target-slot read. It also identified a separate existing parity gap: native compiler-provider target propagation and trace indirect dispatch only resolve ordinary function IDs, while typed-slot executes indirect host callable identities. All five strategies must have positive first-class host-call coverage before claiming semantic parity. Do not exclude that requirement or attribute this gap to the direct-call delta without regression evidence.

Persisted v3 table transport is still an internal codec. Product artifact authentication, source-free build/run, REPL/debug integration and default product cutover remain separate required work. The new direct-call representation has no measured performance claim.

## Authenticated Native correctness result

`cpp-direct-host-call-product-retry-3-2026-10-05` passes the full frontend regression, Native product build, 12 ordinary source positive/negative cases, 190 public-read responses and 20 persisted category edits. Every measured response body and header is validated, committed write state is identical before and after application shutdown, and neither workload requires forced shutdown. Division/remainder pass composed product admission with the canonical completion identity. All 16 guarded commands matched expected exits; 10,023 source snapshots were authenticated and all 44 Rust/Cargo inputs were unchanged.

This is a correctness gate with one short round, concurrency one and no paired Node run. Raw timing fields are not a comparative performance result. Other strategies, first-class host parity and full artifact/tool/default product integration remain open.
