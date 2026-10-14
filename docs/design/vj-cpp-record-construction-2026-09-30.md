# Complete C++ Source Record Construction

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented compiler IR construction. Source record backend execution
and full application correctness/performance remain incomplete.

## Problem and selected operation

The previous literal builder emitted an empty `IR_STRUCT_NEW` before evaluating
fields, then published each field through `IR_STRUCT_SET`. On a field-expression
failure it could substitute `IR_UNDEF` and clear the builder error. That cannot
satisfy the selected complete construction and checked-program boundary.

C++ product builds now emit `IR_RECORD_INIT`. Its result has the checked record
type and its operands contain every declared field, in declaration order. The
opcode is appended so existing numeric opcode identities stay unchanged.
Instruction views, names and effect classification expose the same operation.

The builder evaluates field expressions in source order, retaining their values
in a temporary table indexed by declared field number. Only after all field
expressions succeed does it emit the complete operation. Consequently, a
literal that names fields out of declaration order preserves its evaluation
order without changing the runtime layout.

Duplicate, invalid and missing fields fail construction. A failed field preserves
the original builder error, or records a construction error when none exists.
It does not substitute an undefined value. Implicit defaults are not generated
by this operation; any supported default must be checked and materialized by the
frontend before complete construction. Other historical struct/variant producer
forms still require explicit migration and must not bypass this contract.

## Ownership and failure behavior

The compiler instruction owns its operand table through the existing generic IR
destructor. Up to four fields use inline storage. Larger records allocate a table
for exactly the declared field count, independently of the historical closure
operand limit. Address-space overflow and allocation failures produce builder
errors. The instruction is attached to its module before later allocations, so
failed compilation retains a cleanup owner.

No runtime record is observable before complete construction. This is a compiler
contract, not yet proof of runtime publication or copy semantics. The upcoming
CFG operation must validate the bound layout and field representations, publish
roots for all fields across allocation, and preserve aggregate copy semantics at
assignment, call and return boundaries.

The diagnostic `dump --ir` entry now supplies its source path and prepares source
context before checking, matching the ordinary source identity boundary. Missing
source identity previously caused valid nominal struct declarations to become
error types in this diagnostic entry. This change is not a startup optimization.

## Verification

The maintained compiler test parses and checks real source, then verifies five
field calls in source order and construction operands in declared order, heap
operand storage, the result definition, opcode naming and effect classification.
It injects a compiler-stage expression failure after checking to verify that the
field error cannot be hidden. A generated 300-field source fixture verifies that
record construction is not limited by closure capture operand capacity. Existing
nullable and recursive type ownership checks remain in the same executable.

`tests/fixtures/cppRecordConstruction.vj` also passes the real compiler's IR dump
entry under each C++ build selection. Commands, outputs and source hashes are
recorded in `../plan/evidence/cpp-source-record-construction-2026-09-30.json`.
The maintained compiler regression runs with
`zig build test-cpp-frontend -Dcpp-solution=<selection>`. This target links its
build-owned dependencies, applies the selected sanitizer and SDK settings,
and keeps assertions enabled independently of optimization profile. It does
not require native-link archives left in a previous installation directory.
These are compiler correctness checks, not application benchmarks. The fixture
does not yet execute through the selected record backend.

Next, lower complete construction and field access to the shared checked-CFG
contract and implement them in native, typed-slot, tiered, trace and AOT engines.
Complete HTTP/DB applications still require arrays, capabilities, async execution
and production host I/O. All application performance metrics remain unknown.
Rust implementation and Rust FFI remain unchanged.

## Initial C++ execution integration

Compiler-owned record helpers now lower complete construction, indexed reads and writes, and record copies through the existing C++ call boundary. Layout identities come from the owned checked type graph. Compiler pointer mappings are temporary and do not escape lowering. Parameters, local stores, and returns copy record headers; nested field writes commit through the parent access chain. Rust source and build files are outside this work.

Initial checks executed the native baseline through the ordinary source command: construction returned 1, and assignment, parameter mutation, and return isolation returned 129. The typed-slot backend suite passed eight tests. See `../plan/evidence/cpp-record-source-execution-initial-2026-09-30.json`. These checks establish limited correctness evidence only. Validation of the other execution strategies, additional nested and nullable cases, complete application execution, and all startup and throughput measurements remain pending.

## Cross-strategy source validation

All five build selections now execute the same four ordinary source fixtures: complete construction (1), assignment/parameter/return isolation (129), nested writeback and detached nested copies (1753), and a nullable string field (canonical Null). Each strategy passed its eight-entry backend suite after the runtime-helper boundary regression was added. The helper regression checks nominal layout mismatches, malformed indices, invalid operations, copy isolation, stale handles after collection, and retained roots.

The complete application probe still fails during static module checking because required standard interfaces are missing. No application requests execute. The evidence is `../plan/evidence/cpp-record-source-execution-2026-09-30.json`. These source runs do not establish tiered native promotion or traced record operations: strategy C may execute its interpreter tier, and strategy D treats host helpers as trace boundaries. Full-application startup, throughput, CPU per valid response, tail latency and memory remain Unknown for every strategy.
