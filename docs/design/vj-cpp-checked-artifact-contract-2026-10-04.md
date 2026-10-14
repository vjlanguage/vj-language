# C++ checked program artifact contract

Status: proposed format and acceptance contract. No writer, reader, artifact
execution or performance benefit is implemented by this document.

## Purpose and owner

The reproduced build/run mismatch requires one persisted compilation contract.
Source compilation and artifact admission must both publish the same immutable
`CheckedSourceProgram`; `CheckedProgramInstance` remains the sole value/literal
binding boundary. Artifacts contain checked program data, not a prepared heap,
AST memory dump, old bytecode, backend callbacks or captured OS resources.

Current source authority: `checked_source_program.hpp`,
`checked_program_instance.hpp`, `checked_type_graph.hpp`,
`checked_aggregate_layouts.hpp`, `checked_function_tables.hpp` and
`cpp_scalar_cfg_abi.h` under `engine/cpp/include/vj/`.

The design follows the semantic-state/intermediate-code distinction described in
[Swift serialization](https://github.com/swiftlang/swift/blob/main/docs/Serialization.md).
VJ uses its own finite checked tables and host contracts. No Swift format or
implementation is copied. The intended benefit is build/run interoperability and
an independently verifiable artifact; startup benefit remains a measurement question.

## Alternatives

| Option | Problem | Decision |
| --- | --- | --- |
| Run the emitted legacy bytecode in the old VM | Keeps a second execution/semantic owner | Reject |
| Serialize runtime-bound CFG views | Includes heap handles and borrowed addresses | Reject |
| Embed source in an executable that recompiles on launch | Does not establish compiled artifact execution | Reject as artifact replacement |
| Emit only LLVM bitcode or a native object | Excludes the interpreter; lacks the complete language/host metadata boundary | Backend output only, not the common checked artifact |
| Persist owned checked tables and reconstruct runtime bindings | Supports the five strategies through one language contract | Select for implementation |

## Wire representation

Use an explicit little-endian encoding with checked fixed-width integers and
length-prefixed byte strings. Never write C++ object memory, native `size_t`, bool
layout, ABI struct padding, vector internals or pointers. Use bounded offset/count
pairs in a section directory. Sections cannot overlap; unknown required sections
or schema versions are rejected. Optional diagnostic data is identified explicitly.

The first implementation is uncompressed and deterministic. Compression, mapped
execution and backend code caching require separate evidence; they are not required
to establish this format. No performance estimate is assigned.

| Data | Persistent representation | Admission rule |
| --- | --- | --- |
| Header | Magic, schema version, payload length/digest, required contract versions | Exact magic/version, length bounds and payload integrity |
| Compilation identity | Language/semantic policy, compiler generation, host contract and target requirements | Compare required compatibility identities; no silent legacy interpretation |
| Source graph | Entry identity, canonical module identities and content digests | Source-selected reuse checks the complete transitive graph; changed inputs require normal source compilation |
| Type graph | Explicit kind codes, names/provenance, flags, child edges, field names, variant tags and nominal arguments | Validate each kind's shape, all edges, bounded recursion through IDs and supported representations |
| Type roots | Ordered node indices | Every root resolves; reconstruct canonical signature identities from validated graph |
| Functions | Owned names, signatures, completion types, scalar/local/value counts and ordered numeric tables | Counts and types consistent; no source object or runtime address |
| Blocks/instructions | Explicit opcode-dependent numeric fields, terminators and table ranges | Known opcodes, valid branches/ranges/SSA uses/phi predecessors and operand/result signatures |
| Literals | Unbound string bytes | STRING_CONSTANT refers to a bounded pool index, never a ValueStore handle |
| Globals | Storage types and initializer relationships | Initial state is uninitialized; source initializers run once per fresh instance |
| Closures | Capture entries and function relationships | Valid capture ranges/modes, local/environment/type relationships |
| Hosts | Numeric compiler host identities plus checked nominal/signature references | Known host operation and exact checked signature/nominal contract before binding |
| Locations | Owned module/path dictionary and byte ranges | Valid source identities/ranges; debug metadata cannot contain AST/VM pointers |

Layout plans and type-equivalence representatives are derived data. Reconstruct
them from the validated type graph and owned nominal declaration identities using
the same pure capture mechanisms as source compilation. Preserve graph/table order so program-local layout/signature operands
have the same meaning. Verify that every operand refers to the reconstructed
identity; do not accept an independently supplied conflicting layout plan.

The current ABI structs are execution views, not wire definitions. In particular,
function pointer fields are reconstructed after decoding; instruction reserved
fields have opcode-specific closure meanings and cannot be globally required to
be zero. CheckedFunctionTables descriptors are encoded field by field, without
any borrowed pointer fields. Initial VjValue heap payloads are not persisted.

## Admission, trust and failure

1. Read the bounded header/directory and compatibility identities without starting
   runtime hosts or executing user code.
2. Check complete payload integrity and enforce limits on total bytes, strings,
   functions, nodes, edges, instructions and captures before allocation. All
   offset/count arithmetic uses checked multiplication/addition.
3. Decode into a private construction owner. Verify type graph, tables, host
   identities, source metadata and cross-table relationships. Reuse or extract
   the common checked-CFG verifier; do not create five incompatible validators.
4. Publish immutable program ownership only after all admission checks succeed.
   Instantiate values and hosts separately, then initialize and run.

A payload digest establishes byte integrity, not proof that a compiler checked
source. A producer-completion flag is not authentication. Source-selected automatic
reuse requires a trusted producer record bound to source graph and compilation
contract, with atomic publication and an explicit local trust/storage policy.
The implementation must choose and test that policy before claiming authenticated
source reuse. Direct artifact execution is execution of that program, with full
structural/type/host admission; it cannot by itself prove equivalence to arbitrarily
supplied source text. These evidence boundaries must be explicit in CLI/docs/tests.

Source compilation retains the selected full static-checking rule, including
uncalled bodies before effects. The writer only accepts an admitted complete graph;
it cannot mark deferred, partial or failed checking as complete. Artifact admission
must not smuggle host capabilities through forged types or initialized heap values.
Malformed/incompatible artifacts fail with a diagnostic before user effects.
Automatic source reuse may compile the real source after rejecting stale data;
explicit artifact execution must not fall through to an unrelated source/old VM.

Publication uses a fresh staged file and final atomic rename. Interrupted writers
leave no accepted partial artifact. Cancellation/failure drops the private decode
owner and all staged data. Runtime instantiation failure releases its own values
and code resources without altering the immutable program or another instance.

## Product integration order

Expose one compiler publication API returning immutable checked program ownership.
Use it from both source run and build; move runtime/host setup behind an API that
accepts that owner rather than SemanticAnalyzer. This also enables frontend arena
retirement before user execution, subject to lifetime tests.

Implement writer/reader and replace the owning build/run paths together. Select a
single product-facing artifact command/extension when implementation is ready;
do not add an experimental selector that leaves legacy generation as the final
owner. Native object/executable emission must use the same checked program contract.
The five existing build flags choose execution/code generation strategy; they do
not choose separate source semantics or artifact schemas.

REPL and debugging consume this compiler/instance boundary after their transactional
session and execution-control contracts are qualified. They do not adapt artifacts
back into the old VM. The default switches only after required product entry gates.

## Required correctness and measurement gates

- Source -> artifact -> reader -> instance parity for literals, recursive nominal
  and array types, enum payloads, callbacks/closures, globals, async tasks, hosts,
  errors, cancellation and resource release across five strategies.
- Destroy all frontend source/AST owners before artifact writing and instance
  execution; retain compilation until the last instance/frame/task retires.
- Two independent instances, initialization exactly once per instance, repeated
  instantiation after failure, concurrent construction and bounded allocation failure.
- Round-trip deterministic bytes; unknown versions/opcodes, truncation, overlaps,
  overflow, invalid references/types/hosts/captures and tampering reject before effects.
- Trusted producer/source-graph record tests: changed uncalled body, changed import,
  stale compiler/host policy, forged record, interrupted publication and relocation.
- Actual ordinary product build-then-run and packaged execution, plus interactive
  and debug gates before full/default cutover.
- Separate cold source and valid-artifact hot startup; same real read/write inputs,
  output/error/storage contracts, response validation and lifecycle work as Node.
  Publish absolute values, paired variation, CPU/memory and every failed pair.

This work does not redesign the standard library or activate Rust. It does not
resolve the separately measured Tiered/AOT write-tail attribution gap by assumption.

## Confirmed nominal-identity prerequisite

The pre-identity generation of `CheckedTypeGraph::canonicalize` distinguished
source nominal nodes using admission-only `SourceNominalOrigin` AST declaration
identities and enum alternative indices. That temporary provenance was discarded after source capture.
Calling canonicalization on decoded node shapes without this provenance treats
records as independent low-level nominal terminals and can change signature IDs.
Consequently that generation's node table alone was insufficient to reconstruct the same
canonical partition. This is a source-confirmed artifact correctness prerequisite,
not a measured startup bottleneck.

The replacement graph must own compilation-local nominal declaration IDs and
synthetic enum payload alternative IDs. Assign them while admitting live source
provenance; never retain or serialize AST addresses. Persist the owned IDs, validate
that repeated declarations have consistent module/location/schema and alternative
relationships, and canonicalize source and decoded graphs from the same owned
metadata. Low-level IR nodes without admitted source provenance retain their
explicit independent nominal identity. Test that imported/re-exported aliases,
generic instances, recursive nominals and enum payloads retain equivalence and
layout/signature operands after frontend destruction and wire round trip.

Do not serialize unchecked canonical representatives to conceal this missing
owner, or fabricate AST objects to feed the old source-only canonicalizer. The
reader/writer cannot be accepted before this prerequisite and shared validation
are implemented. The compiler-publication generation's source-run gates do not
qualify this artifact behavior.

## Mature identity mechanisms applied to this prerequisite

| Primary source | Mechanism | VJ decision and cost |
| --- | --- | --- |
| [Swift serialization](https://github.com/swiftlang/swift/blob/main/docs/Serialization.md) | File-local declaration and type IDs with indexed records | Own nominal declaration IDs separately from type-node IDs; decoder validates both tables. Additional declaration metadata, no AST reconstruction. |
| [Go pkgbits](https://go.dev/src/internal/pkgbits/doc.go) | Explicit primitive encoding and relocation references, including interned string references | Encode bounded table references field by field; shared recursive nodes remain references. Requires synchronized schema/reader validation; VJ retains its selected fixed-width format. |
| [Rust metadata](https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html) | Compiler-version and dependency identities accompany semantic metadata | Record compiler/semantic/host/dependency contracts separately from local declaration IDs. Identity hashes do not authenticate arbitrary producers or prove source checking. |

These mechanisms address persistent identity and compatibility, not the selected
execution language or a measured throughput bottleneck. The chosen VJ sequence is:
retain owned declaration/alternative IDs during source capture; canonicalize from
that owned data; expose validated construction for decoded graphs; round-trip
nominal equivalence and function/layout operands; integrate artifact build/run.
Research does not qualify these steps as implemented. Existing source-run benchmark
acquisition continues against its frozen compiler-publication generation.

## Owned nominal identity implementation checkpoint

`CheckedTypeNode` now retains `nominal_declaration_id` and `nominal_alternative`.
Source capture assigns declaration IDs in the same node encounter order previously
used by canonicalization. Canonicalization consumes these owned numeric fields;
it no longer accepts borrowed AST origins. Independent low-level IR nominals keep
zero declaration IDs and remain distinct node terminals. Synthetic enum payload
records share their owner's declaration ID and retain their alternative index.

These IDs identify declarations only inside the owning captured program graph.
The writer may persist that graph's local IDs with its tables; loading another
graph cannot establish identity by comparing the numbers. Cross-artifact graph
composition requires validated declaration provenance and explicit ID relocation.
Compiler/dependency/generation identities remain separate compatibility contracts.

Source review and Native checked-frontend regression passed. Evidence is retained in
`docs/plan/evidence/cpp-owned-nominal-identity-2026-10-04/`. The change does not expose
an unchecked decoder constructor, implement the reader/writer, prove round-trip
admission, or qualify performance. The completed compiler-publication matrix
retains its own earlier source/binary identities.

## Owned type-table admission implementation contract

Source/IR capture and decoded-table construction must use one finalization
boundary. Validate ABI count bounds, kind-specific child counts, all references,
record/enum field and tag tables, and the ownership of optional metadata before
canonicalization. Owned declaration IDs require module/name/location provenance;
repeated declaration/alternative IDs require consistent schema. Synthetic payloads
must be referenced by their parent's matching enum alternative. Following partition
refinement, one declaration with equivalent generic arguments cannot have different
field schemas. Canonical representatives are recomputed, never imported.

Construction is private until finalization succeeds; failure returns a diagnostic
and no graph. Byte decoding must independently enforce input/allocation limits
before materializing these tables. Graph admission establishes structural/type
identity consistency, not authenticated source provenance, executable CFG safety,
host authority or full source checking. Those remain program/producer boundaries.

## Owned type-table admission checkpoint

The common finalization boundary is implemented in `CheckedTypeGraph` and used by
source capture, IR capture, and `admit_owned`. It validates references, schemas,
reflection metadata domains and declaration consistency, rejects unguarded wrapper
cycles, and recomputes canonical identities. Enum payload ownership resolves the
matching declaration and canonical applied arguments after all applications are
indexed, so table order does not select a different specialization.

Native checked-frontend regression and two source reviews passed for the corrected
generation. Evidence: `docs/plan/evidence/cpp-owned-type-admission-review-fix-retry-1-2026-10-04/`.
Rust/Cargo source hashes are unchanged. The reader/writer, complete checked-program
admission, ordinary artifact build/run, and five-product qualification remain open.
This checkpoint makes no performance claim and does not add generic source enums.

## Type-section encoding implementation contract

The initial type-section schema uses `VTG1`, a 32-bit schema version, 32-bit node
and root counts, then ordered node records and root references. Integers are
little-endian. Each node stores kind, reflection kind/visibility, four defined
flags, a zero reserved byte, 64-bit source offset/array length, local declaration
and alternative IDs, length-prefixed name/module bytes, child/argument references,
field-name bytes and signed 64-bit tag bit patterns. No native padding, pointers,
layout plans or canonical representatives are encoded.

The reader first traverses the entire bounded byte span without materializing
node/string/reference tables. It rejects unknown schema/kind/flag values,
truncation, trailing data and invalid references, and enforces independent byte,
node, root, edge/tag, field-name and total string-byte limits. Only a successful
first traversal allows allocation during the second traversal; owned graph
admission then verifies semantic shape/identity relationships and recomputes
canonical representatives. Count limits bound table cardinality; they do not
constitute an exact allocator-byte or allocation-failure guarantee.

This section codec is not a complete artifact container: compiler/host/source
compatibility identities, directory/digest, executable tables and common CFG
admission remain required. A successful type-section round trip cannot authorize
execution or prove source equivalence. Generic enum structural-table support does
not change the source language's current generic-enum acceptance rule.

### Type-section verification checkpoint

The codec and focused Native ReleaseFast frontend regression passed, including
all truncation boundaries, deterministic byte/identity round trips and malformed
field/reference/limit cases. Two source reviews passed. Evidence is retained at
`docs/plan/evidence/cpp-type-section-codec-2026-10-04/`; the captured Rust/Cargo
inventory is unchanged. This does not qualify the complete program artifact.

The next shared-verifier extraction starts from `copy_and_validate` and
`validate_program_body` in `engine/cpp/src/typed_slot_interpreter.cpp`. The current
checks build execution-owned functions and depend on runtime types, callable
signatures and state layouts. Decoded unbound program tables must be checked before
runtime binding; constructing a runtime merely to validate input is not the target
boundary. Preserve these checks while separating owned table/type validation from
instance handle/layout relocation. Allocation exceptions must be contained by the
external artifact admission API, rather than escaping a CLI or C boundary.

## Shared function-admission extraction contract

The first extraction moves the existing single-function `copy_and_validate` body
from the interpreter into `checked_cfg_admission.hpp` as `admit_cfg_function`.
Its output is an owned `Function` plus value-type facts, with no ValueStore,
ProgramStateLayout, runtime hosts or backend code. The execution-side wrapper
retains optional diagnostic profiling and forwards the existing validation modes.
The bounded slice helper belongs to this admission owner; no second validator is
introduced. Archived-body comparison qualifies preservation separately from tests.

This extraction preserves existing checks rather than asserting that they are a
complete verifier for untrusted programs. Program-wide type/signature identities,
SSA dominance, host contract authority, literals/globals/capture layout relationships
and complete-body policy remain required before decoded programs are publishable.
Resource count limits must precede allocations. Runtime binding and root analysis
remain instance-owned; an artifact reader must not start a runtime to validate data.

### Shared function-admission verification checkpoint

The shared extraction, archived-body comparison and Native ReleaseFast regression
passed. Two source reviews approved the extraction; the unused previous slice
helper was removed and the final cleanup regression passed against stable hashes.
Evidence: `docs/plan/evidence/cpp-shared-cfg-admission-cleanup-2026-10-04/`.
Rust/Cargo is unchanged. This establishes reusable single-function checks only;
common unbound program-level admission and complete artifact build/run remain open.

## Shared program-body admission extraction contract

`admit_cfg_program_body` receives a structurally admitted caller, a bounded
function catalogue accessor, and the caller's bounded immutable global scalar-type
accessor. It preserves the existing direct/indirect call, closure capture, global
operation and host-value identity checks without accessing TypedSlotProgram or
ProgramStateLayout. The runtime wrapper selects its existing per-function layout
and adapts only readonly metadata access; no execution state is created by admission.

The catalogue/accessors must cover their declared counts and retain stable borrowed
references during validation. Every body must have completed structural admission
and have its derived value/local types installed. The catalogue index is checked
before access. Declaration-only lazy bodies retain their existing policy; persisted
complete-program admission must separately enforce complete-body requirements.

This shared interface belongs to compiler/program admission, not the public standard
library. It supports backend/automation artifact validation and makes the checking
boundary inspectable without a running heap. Its complexity cost is two readonly
accessor contracts; it introduces no separate semantics or artifact execution lane.
Full nominal signatures, dominance, host authority and type/literal/layout relocation
remain required before accepting an executable artifact.

### Shared program-body verification checkpoint

The pure catalogue/global-type extraction passed source reviews, saved-body
comparison and the corrected Native ReleaseFast frontend regression. Evidence:
`docs/plan/evidence/cpp-shared-program-admission-retry-1-2026-10-04/`.
The initial fixture-mode failure is retained separately. Source hashes remained
stable, the process group retired, and Rust/Cargo remained unchanged. Full nominal,
host-authority and dominance checks and ordinary artifact build/run remain open;
this checkpoint makes no performance or complete-program authorization claim.

## Reachable SSA dominance admission contract

LLVM's [well-formedness rule](https://llvm.org/docs/LangRef.html#well-formedness)
requires definitions to dominate uses; a typed reference alone is insufficient.
Go's [dominator implementation](https://go.dev/src/cmd/compile/internal/ssa/dom.go)
uses Lengauer-Tarjan with integer work arrays and skips unreachable predecessors.
Its alternative iterative intersection implementation documents expensive deep
walks. VJ selects integer-indexed LT analysis and iterative DFS/path compression,
then Euler tree intervals for constant-time dominance queries. It does not copy
Go source. Work storage scales with blocks, CFG edges and values, rather than a
block-by-block dominance matrix. Actual admission cost needs measurement.

After structural/scalar validation, check ordinary operands before the using
instruction, terminator operands at block exit, and phi inputs at the corresponding
predecessor exit. Parameters are available from entry; a same-block definition must
precede its use. Loop phi inputs may read a header phi at a backedge exit. Blocks
unreachable from entry retain structural/type checks but do not supply definitions
to reachable uses; unreachable predecessor edges do not constrain executable
path dominance. Lazy declarations retain existing declaration-only admission;
complete artifacts still require complete bodies at the program owner.

The check is shared by execution admission and future decoded-program admission.
It starts from structurally valid bounded block/value tables and performs no
runtime binding or user effects. Exhaustive three-block successor graphs are
compared with an independent removed-definition reachability oracle, with shuffled
physical block order; dedicated cases cover forward use and phi edge semantics.
Full host/nominal/literal/layout admission remains separate. This fixes a correctness
prerequisite, not a confirmed source-startup or request-throughput bottleneck.

### Reachable SSA dominance verification checkpoint

Shared function admission now enforces reachable SSA dominance and rejects entry
phi instructions. The final Native ReleaseFast regression passed 6,174 exhaustive
three-block oracle comparisons plus dedicated same-block, merge, loop and entry-phi
cases. Two source reviews passed after the entry-phi gap was corrected. Evidence:
`docs/plan/evidence/cpp-cfg-dominance-entry-phi-2026-10-04/`.
Source hashes stayed stable, the build group retired, and Rust/Cargo was unchanged.
Earlier checkpoint statements listing dominance as open describe their earlier
source generation; this reachable-value gate is now implemented. Complete host,
nominal signature, literal/layout and artifact product gates remain open.

## Owned callable catalogue metadata admission contract

A callable catalogue carries canonical signature and completion identities, not
arbitrary type-node indices. Resolve those identities from the freshly admitted
type graph; missing, zero or partition-hole identities cannot name a signature.
The signature must be a supported nonvariadic function with the exact parameter
count. An async function's signature result must be Task, while its completion
identity names that Task's inner type. A synchronous completion names the signature
result directly. Require exact canonical completion identity, so distinct nominal
records cannot substitute for one another merely because both use HANDLE storage.
Parameter and result scalar storage categories must match their owned type nodes.

This shared pure check runs before source-program publication and will apply to
decoded catalogue metadata. It does not construct runtime values or recheck ASTs.
It belongs to compiler admission, supporting inspectable backend/automation build
artifacts at the cost of a graph-identity index and one catalogue pass. No standard
library scope is added. Source provenance/host authority, per-value nominal type
propagation, array/record layout availability and program operand type compatibility
remain separate gates. A coherent catalogue does not by itself make code executable
or prove it originated from checked source. Added validation cost is unmeasured.

### Callable catalogue metadata verification checkpoint

The pure signature/completion catalogue validator is integrated before source
publication. Native ReleaseFast regression and two source reviews passed, including
same-storage distinct nominal completion rejection and type-section reconstruction.
Evidence: `docs/plan/evidence/cpp-callable-signature-admission-2026-10-04/`.
Source hashes stable, build group retired, Rust/Cargo unchanged. Host authority,
per-value nominal relationships, layout/literal admission and complete artifact
build/run remain open; this checkpoint makes no performance claim.

## Host signature metadata admission contract

Host signature metadata maps compiler host operation IDs to owned graph node
indices. A shared pure validator resolves those IDs against the compiled host
contract and matches complete result/parameter shapes through its finite validated
host-type DAG. It checks fixed arity, nullable/array/task/callable constructors,
nominal versus enum anchor shape and required nominal presence. Dynamic host arrays
cannot silently accept fixed-length types. Erased ANY cannot enter the checked graph.

Nominal equality compares graph identities with nominal anchors supplied by the
trusted compiler/stdlib owner; a type name is never authority. Source publication
retains its canonical declaration authentication and invokes metadata matching
before layout or runtime binding. The low-level validator does not authenticate
caller-supplied anchors, their field layouts, source bytes or producer records.
An artifact reader must establish its own trusted host-anchor contract before it
can use the same matching code. Persisting an anchor table alone is insufficient.

The mechanism belongs to compiler admission, improves inspectability of backend
and automation artifacts, and introduces no new standard-library API. Its cost is
one nominal-table scan and bounded host-DAG matching per signature. Startup cost is
unmeasured; no request-throughput gain is assigned. Tests use explicit synthetic
anchors to check coherence, not to prove source or host capability authentication.

### Host signature metadata verification checkpoint

The shared owned-graph matcher is integrated into source publication before layout
capture. Native ReleaseFast frontend regression and two source reviews passed for
primitive, optional, nominal and reconstructed signature metadata. Evidence:
`docs/plan/evidence/cpp-host-signature-metadata-2026-10-04/`.
Source hashes stable, build group retired, Rust/Cargo unchanged. Trusted nominal
anchor/field-schema authority for decoded programs and complete artifact build/run
remain open. This checkpoint does not qualify performance or capability provenance.

## Owned program-table construction boundary

`CheckedProgramTables` groups the compiler/decoder construction data previously
spread across `CheckedSourceProgram` fields: host anchors/signatures, callable
identities/names, globals/initializers/captures, unbound literals, admitted type graph,
entry and numeric function tables. It is mutable construction data and does not
authorize execution. The source program privately owns it and exposes a const view
for future encoding. Runtime-bound views/values remain instance-owned, while the
layout plan remains separately derived from admitted types. No unchecked publication
factory is introduced by this extraction.

`validate_program_metadata` combines catalogue identity/count validation with entry,
name, borrowed-pointer neutrality, uninitialized-global, unique initializer,
capture scalar/mode and literal-pool-reference checks. Initializers must be
parameterless synchronous void functions and cannot reuse the entry identity.
Canonical callable and host signature metadata checks run through this common
boundary at source publication; the earlier standalone host pass is removed.
Literal reference checks are pure and shared with the existing instance binder.

This is a prerequisite for a complete owned-program admission API, not its final
implementation. Whole-CFG checks, capture target relationships, definite local
initialization, per-value nominal flow, layout operands and trusted host anchors
remain necessary. A const table view is data exposure, not producer/source
trust. Decoder allocation limits and external exception containment remain required.
Backend/automation artifacts benefit from one inspectable transport owner; the
complexity cost is a single table aggregate and shared metadata validation. There
is no new standard-library feature, runtime selector or performance claim.

### Owned program-table verification checkpoint

Owned transport consolidation and the unified final metadata gate passed Native
ReleaseFast frontend regression and two source reviews. Instance source matches
its saved predecessor after field-path normalization. Evidence:
`docs/plan/evidence/cpp-owned-program-tables-2026-10-04/`.
Source hashes stable, build group retired, Rust/Cargo unchanged. The const transport
view does not open decoded publication: capture/initialization/layout/nominal use
and host-anchor authority remain required before that factory and artifact build/run.

### 2026-10-04: shared closure capture admission checkpoint

The runtime delegates capture inference and agreement to a shared catalogue API.
The immutable prefix is preserved; failed private construction tails must be
rolled back or discarded. Raw scalar capture domains are rejected before enum
narrowing. Native ReleaseFast frontend regression and two source reviews passed;
source hashes remained stable and the build process group retired. All 44
Rust/Cargo baseline hashes remain unchanged. Evidence:
`docs/plan/evidence/cpp-shared-capture-admission-2026-10-04/`.

This reduces duplicate admission ownership for source and artifact paths. It is
core compiler/runtime infrastructure for backend and automation correctness, with
no new language feature or selector. Complete decoded publication, artifact
build/run and five-product qualification remain open. Current-generation startup
and throughput ratios are unknown; earlier benchmark generations do not qualify
this change.

### 2026-10-04: definite local initialization checkpoint

Shared program-body admission now checks assignment before reachable local loads
and closure capture reads. Parameters and admitted captures begin initialized;
stores terminate uninitialized-state paths. Branch joins, loops and suspend/resume
are covered. This follows the every-path requirement in
[Java definite assignment](https://docs.oracle.com/javase/specs/jls/se25/html/jls-16.html)
without adopting Java surface semantics. The per-read-slot search uses O(B+L)
space and O(R*(B+I+C)) worst-case time; benchmark cost is unmeasured.

Native ReleaseFast frontend regression and two source reviews passed. Source hashes
stable, child reaped, group retired, Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-local-initialization-admission-2026-10-04/`.
This core correctness gate supports backend/automation verification; no new feature
or selector is added. Complete decoded publication, nominal/layout operand and
host-anchor contracts, artifact build/run and five-product qualification remain
open. Current-generation performance is unknown.

### 2026-10-04: composed numeric program CFG admission

`admit_program_cfg` now composes metadata, structural/SSA/borrow, capture and
cross-function/local-initialization checks on a private owned catalogue. Deferred
functions are rejected even when uncalled; entry parameters/closure state and
initializer closure state are rejected. Failure discards derived state and leaves
owned input tables unchanged. This is core backend/automation verification
infrastructure; the complexity cost is one composed admission owner, with no
new feature, selector or duplicate scan added to the source-product path.

Native ReleaseFast frontend regression and two source reviews passed. Tests cover
valid composition, malformed CFG and uncalled deferred bodies; entry/initializer
closure branches have source review only. Source hashes stable, process group
retired, Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-program-cfg-admission-2026-10-04/`.

This API is not executable publication authority. Host-anchor, nominal/layout
operand and external allocation/error contracts remain before full artifact
publication and ordinary build/run integration. Five-product qualification and
current-generation performance remain unestablished.

### 2026-10-04: shared host nominal schema checkpoint

Source publication and composed numeric CFG admission now check compiler-owned
host field schemas for HTTP, filesystem, database, crypto, routing and JSON. The
signature matcher is shared with nested field validation. Recursive JSON compares
nominal anchors without schema expansion. Existing source-origin authentication
remains separate; matching fields does not establish trusted declaration identity.
This is core boundary verification for backend/automation correctness. Complexity
is bounded schema matching; no standard-library surface or execution selector changes.

Native ReleaseFast frontend regression and two source reviews passed. Focused
negative tests cover nested nullable/scalar/array/nominal mismatches and recursive
JSON; schema declarations were source-reviewed. Hashes stable, child/group retired,
Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-host-nominal-schemas-2026-10-04/`.

Complete decoded publication still requires producer/source authority and per-value
nominal/layout operand contracts. Ordinary artifact build/run, five-product gates
and current-generation performance remain unestablished.

### 2026-10-04: aggregate primitive layout admission

Composed numeric CFG admission now derives aggregate descriptors from the owned
checked graph and validates record/array layout membership, kinds, construction
counts/storage, constant field indices, read/update storage, fixed lengths and
append restrictions. This core correctness gate needs no runtime heap and adds no
feature or selector. Exact nominal receiver/member flow, host optional/variant
operations and dynamic array bounds remain separate requirements.

Native ReleaseFast frontend regression and two source reviews passed. Source
hashes stable; child and process group retired; Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-cfg-layout-admission-2026-10-04/`.
Complete decoded publication, ordinary artifact build/run, five-product acceptance
and current-generation performance remain unestablished.

### 2026-10-04: source-produced CFG admission integration coverage

The three source fixture helpers now submit successful product-compatible
zero-parameter programs to the composed numeric gate before runtime binding.
Parameterized unit entries are explicitly excluded. Native ReleaseFast frontend
regression passed with 20 successful catalogue admission invocations (not 20
independent workloads). Two source reviews passed; source hashes stable; child
and group retired; Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-real-source-cfg-admission-2026-10-04/`.

This broadens core compiler/runtime correctness coverage for backend/automation
and validates the assembled gate on real lowering output. It changes test coverage
only. Full nominal flow, artifact authority/wire/product integration, five-product
qualification and current-generation performance remain unestablished.

### 2026-10-04: owned global canonical types

Owned global declarations now retain canonical graph identities independently of
scalar storage. Source publication populates a parallel identity table; metadata
checks counts, canonical representative membership and storage compatibility.
The callable storage mapper is shared unchanged. This core backend/automation
contract preserves distinct nominal globals sharing HANDLE storage, with one
identity word per global and no new language feature or execution ABI.

Native ReleaseFast frontend regression passed, including 20 successful eligible
source-produced catalogue admissions. Two source reviews passed; hashes stable;
child/group retired; Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-owned-global-types-2026-10-04/`.
Per-value nominal operand flow and full artifact authority/publication remain open;
ordinary artifact build/run, five-product gates and current-generation performance
are not established by this result.

### 2026-10-04: owned capture canonical types

Capture rows now retain canonical declaration type identities independently of
scalar representation. All complete source lowering paths provide the identity
sink; global captures skip both tables. Metadata admission checks parallel counts,
canonical identity membership and storage. This core backend/automation contract
costs one identity word per capture, adds no feature and leaves the C ABI unchanged.

Native ReleaseFast frontend regression passed with 20 successful eligible source
catalogue admissions. Distinct same-storage nominal IDs and malformed metadata
are covered. Two source reviews passed; hashes stable; child/group retired;
Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-owned-capture-types-2026-10-04/`.
Full source/target-local nominal flow, artifact authority/publication, ordinary
artifact build/run and five-product performance gates remain open. This checkpoint
has no current-generation performance conclusion.

### 2026-10-04: closure constructor nominal agreement

Program metadata admission now compares ordered target slot/canonical type/mode
layouts across every constructor of a closure code identity. Empty environments
are distinguished from unreferenced targets; raw target, slices and local slots
are bounded before indexing. Canonical capture metadata admission precedes this
gate. This core backend/automation type check is a linear instruction/capture scan;
startup cost remains unmeasured. Source-local nominal flow is not yet proven.

Native ReleaseFast frontend regression passed with 20 successful eligible source
catalogue admissions. Same-HANDLE different-type rejection and malformed layouts
are tested. Two source reviews passed; hashes stable; child/group retired;
Rust/Cargo unchanged. Evidence:
`docs/plan/evidence/cpp-capture-nominal-relationships-2026-10-04/`.
Full nominal flow, artifact authority/publication, ordinary artifact build/run and
five-product gates remain open; current-generation performance is unknown.

## Complete program-table transport checkpoint

`CheckedProgramTablesCodec` now defines VPT1 transport for the entire unbound owned table catalogue, including nested VTG1 types, host maps, callable metadata, globals/captures and their canonical types, literals, descriptors and all numeric CFG arrays. Wire fields are explicit little-endian values; unordered host maps are sorted and decoded keys must be strictly increasing. Function views, counts derived from arrays, ABI padding and runtime initialization/heap values are not persisted.

A nonallocating outer preflight bounds all table/string ranges and cumulative rows, SSA values and local slots before materialization or numeric CFG admission. The nested type codec has its own preflight/admission. Encoding rejects incoherent or over-limit construction owners; decoding returns only a construction owner and reuses `admit_program_cfg`. This is the shared transport component, not an execution capability or the complete artifact envelope. Exact nominal flow, host/source authority, compatibility/provenance and CLI publication remain separate required gates.

Evidence: `docs/plan/evidence/cpp-program-tables-codec-2026-10-04/`. Native ReleaseFast/eager frontend regression exited zero with stable pins, group retirement and unchanged Rust/Cargo inventory. Twenty eligible complete-source catalogue admission invocations now pass full encode/decode/deterministic-reencode before binding the original source owner. Synthetic malformed/range/limit cases passed. Neither decoded execution nor a startup/performance change is established.

Disposition: core compiler/artifact transport. It supports reproducible backend/automation build outputs and gives agents one explicit persistent field contract. Complexity cost is a versioned codec, bounded two-pass reader and shared admission, without a new language/standard-library feature or a Rust change.

## Host operation admission design

Status: implemented and verified for direct calls and direct-SSA indirect host targets; complete nominal/dynamic flow remains pending. The numeric CFG verifier binds each `CALL_HOST` to its declared function value, but that is not proof of operation membership or its compiler contract. Complete table admission must reject unknown/mismatched module-operation pairs, wrong arities/storage signatures and incompatible completion identities before publication.

Compiler host operations use the existing compiler-owned contract DAG and captured source-host signature metadata. Source-published hosts require that metadata; compiler-internal string helpers have primitive DAG signatures and no source declaration. Direct aggregate completions must identify the layout derived from their captured result type; primitive/task/nullable completions use their compiler contract identity, matching the existing producer.

Optional, variant and integer helpers are separate compiler-internal modules with explicit operation sets. Validate their shapes, storage contracts and layout membership; enum construction/projection/test discriminants must be admitted constants belonging to the selected variant layout. Dynamic presence, bounds and divide-by-zero remain runtime conditions. This is operation/storage admission, not proof of exact nominal value flow or source/host provenance. The shared source catalogue round trips and malformed operation fixtures are required gates. No Rust change or execution publication is introduced.

Known indirect host targets are resolved from all `HostFunctionId` SSA definitions before checking calls, independently of block serialization order. Their call-site module/operation fields are not authoritative: indirect calls use the referenced definition and the same arity, storage and completion contract as direct calls. Targets flowing through locals, phi nodes or other dynamic sources still require the separate full function-type flow gate; this check does not authorize decoded execution. Regression fixtures cover indirect arity, argument/result storage, completion identity and cross-block definition lookup.

Verification: `docs/plan/evidence/cpp-host-indirect-admission-2026-10-04/`. Native ReleaseFast/eager frontend regression passed, including 20 complete-source catalogue round trips. All 861 pinned inputs remained stable, all owned build processes retired and 44 Rust/Cargo hashes were unchanged. Both source reviews approved the indirect delta. This does not qualify decoded execution or performance.

## Exact value-flow redesign

Status: selected design; implementation in progress. The existing numeric ABI deliberately describes storage, not language types. Source expressions and named locals lose their checked canonical identities during lowering. Reconstructing a function signature from compatible scalar parameters is unsound, and reconstructing nominal records from layout shape conflates separate declarations.

The owned function transport will carry graph-local canonical type anchors for SSA values and local slots. Source checking supplies anchors before its AST/type objects are released. Compiler-generated intermediate values may initially have zero anchors; zero means unresolved and never means any type or an execution permit. Transport remains a construction owner. Final publication requires every used value/slot to resolve through instruction constraints, with no unresolved sensitive values. The final gate must validate operand/result types, local/global/capture transfers, phi merges, direct and indirect signatures, aggregate receiver/member/element identities, nullable operations, variant payloads, task completion and returns. Source annotations are inputs to validation, not proof of instruction correctness.

The first implementation step retains source-expression and named-local anchors, validates count/range/canonical/storage coherence, and persists them in wire version 2. Version 1 is rejected by the new reader; no old-format adapter is introduced. Generated temporary identities will be resolved by a separate shared instruction constraint pass before immutable decoded publication. This sequence does not relax the existing no-decoded-execution boundary.

References: [WebAssembly instruction validation](https://webassembly.github.io/spec/core/valid/instructions.html) makes calls/locals depend on explicit type contexts. [LLVM opaque pointers](https://llvm.org/docs/OpaquePointers.html) separates storage representation from frontend semantics; VJ must retain its own nominal identities above that boundary. These mechanisms motivate owned typed data and validation, not adoption of either language's external semantics. Cost: two bounded integer arrays and a future shared constraint pass; benefit: one verifiable compiler/artifact contract for backend and automation programs and agent repair.

Source-anchor implementation checkpoint: Native ReleaseFast/eager frontend regression passed with 20 complete-source catalogue admission/roundtrip invocations, stable 905 inputs and unchanged 44 Rust/Cargo files. Both read-only reviews approved. See `docs/plan/evidence/cpp-source-type-anchors-2026-10-04/`. This verifies retained owned anchors and VPT wire version 2, not complete value-flow constraints, executable publication or a performance improvement.

### Exact transfer and callable constraint pass

The next shared pass uses a disjoint-set constraint graph over all admitted SSA values and local slots. It seeds source anchors, callable parameters/results, globals and captured environment identities, then unifies local loads/stores, phi inputs and capture transfers. Direct function/closure values carry their exact canonical function signature. Direct and captured source-host calls impose the signature's exact argument/result identities. Indirect calls subscribe to the callee's constraint component and validate its resolved function signature; parameter/result constraints can resolve other pending calls. Conflicting nominal identities reject even when storage categories match. A final storage check validates every resolved component.

The pass uses union by size, path compression and pending-call work lists, so it does not repeatedly scan all instructions or enumerate compatible runtime targets. Unresolved components are explicitly counted; they remain construction data until aggregate/nullable/task/primitive constraints resolve them and the final complete publication gate rejects any remaining required unknowns. This pass introduces no decoded execution authority, fallback signature guessing or alternate product path.

The pending-target subscriptions are sparse: only unresolved indirect callees occupy a watcher entry, avoiding one vector object per SSA/local state. A focused relation fixture registers a downstream indirect call before the call that returns its target, verifies awakening and exact-signature rejection, and explicitly checks that a missing producer remains unresolved. This relation fixture isolates constraints; instruction dominance/ordering is established by the preceding separate CFG gate in composed admission.

Exact-transfer checkpoint: `docs/plan/evidence/cpp-exact-type-transfer-sparse-2026-10-04/` records a successful Native ReleaseFast/eager frontend regression, 20 complete-source catalogue roundtrips, stable 906 inputs, retired owned processes and unchanged 44 Rust/Cargo files. Both source reviewers approved, including sparse subscriptions and delayed-call awakening tests. Full aggregate/nullable/task/primitive constraints and complete decoded publication are still unimplemented; unresolved construction components are reported rather than treated as Any. No startup or runtime improvement is claimed.

### Exact aggregate constraints

Record/array primitives must bind their receiver/result to a canonical type whose derived layout matches the instruction. Construction validates each exact field/element type; read/borrow-read validates the selected child type; write/append validates the replacement and preserves the aggregate identity; copy preserves identity. Scalar index/arity/layout checks remain prerequisites. Record field indexes use admitted integer constants.

A runtime layout can coalesce representation-equivalent types, so reverse layout lookup is not assumed to establish semantic equality. A unique canonical candidate can seed the type. With multiple candidates, an existing exact source/call/transfer identity selects the node; otherwise the constraint waits on that value component. Unresolved ambiguity remains construction data and cannot authorize final publication. Aggregate constraints use the same sparse work list as indirect calls, allowing a projected callable field to resolve an awaiting indirect call without whole-program rescans.

Exact-aggregate checkpoint: `docs/plan/evidence/cpp-exact-aggregate-callback-2026-10-04/` records a successful Native ReleaseFast/eager frontend regression with 20 complete-source catalogue roundtrips, stable 906 inputs, process retirement and unchanged 44 Rust/Cargo files. Both reviews approved record/array constraints and projected callable awakening. Relationship fixtures cover same-storage nominal rejection, child identity and indirect arity; ambiguous unseeded layout identity remains construction-only. Optional/variant/task/primitive constraints and final publication still require implementation. No measured performance conclusion is introduced.

### Exact variant constraints

Compiler-generated variant helper calls use the same graph/layout constraints as aggregates. Their completion layout must select an exact variant type, construction binds its optional payload to the selected alternative's canonical child, projection binds its result to that child, and copy preserves the receiver identity. Tag/test still rely on the prior integer/Boolean storage contracts. Admitted constant discriminants identify alternatives; neither equal Handle storage nor the same numeric discriminant establishes equality between distinct variants. Variant projections can resolve downstream callable constraints through the shared work list. Internal helper function identities and optional/task/primitive completeness remain separate required work before decoded publication.

Exact-variant checkpoint: `docs/plan/evidence/cpp-exact-variant-types-2026-10-04/` records successful Native ReleaseFast/eager regression, 20 complete-source catalogue roundtrips, stable 906 inputs, process retirement and unchanged 44 Rust/Cargo files. Both source reviews approved variant/payload identity constraints and projected callable awakening. This establishes direct compiler helper constraints, not full internal-helper/optional/task/scalar completeness or decoded publication. No performance gain is claimed.

### Exact optional constraints

The optional helper's numeric inner identity is a representation contract, not the canonical nullable type. Resolve owned nullable nodes (or two-way null unions) to their exact child. Wrap constrains its payload to that child; Unwrap constrains the result; presence checks still authenticate the receiver's inner contract. Array optionals must match the exact child's derived array layout. Multiple canonical nullable types can share a representation identity and must wait for an exact flow/source anchor rather than be conflated.

Canonical None with inner identity zero is context-polymorphic absence: its resolved type may be Null or an admitted nullable type. It does not imply a particular payload type. If unanchored, it remains unresolved construction data until its context constrains it; it never supplies an Any execution capability. This preserves the producer's contextual null conversion, which reuses the absence value while retaining the final checked nullable source anchor.

Exact-optional checkpoint: `docs/plan/evidence/cpp-exact-optional-types-2026-10-04/` records successful Native ReleaseFast/eager frontend regression, 20 complete-source catalogue roundtrips, stable 906 inputs, process retirement and unchanged 44 Rust/Cargo files. Both source reviewers approved. Fixtures verify nominal nullable-array transfers, scalar inner contracts and typed/contextual/unresolved absence. Null-union and ambiguous candidate branches are source-reviewed, not separately isolated by this fixture. Task/scalar/internal-helper completeness and final decoded publication remain required. No performance gain is claimed.

### Exact await and resume ownership

Await is a typed transfer from `Task<T>` to one resume value of canonical type `T`. The Suspend completion word must be canonical and storage-compatible. Its resume block must start with exactly one matching ResumeValue, cannot be the entry block, and cannot have ordinary branch predecessors. Every ResumeValue must belong to a suspend target in an asynchronous function. Multiple suspensions may share a resume block only when their exact completion type agrees. Runtime completion/absence/failure remains runtime work.

The constraint owner seeds a unique Task<T> candidate from the completion contract when necessary, binds the resume SSA value to T, and checks the resolved awaited task against T after shared propagation. Ambiguous unresolved task identities remain construction data. No nonzero completion number or matching scalar storage substitutes for the exact child contract. This closes both nominal completion substitution and fabricated resume control flow before decoded publication.

## Exact await and resume checkpoint

Suspend now constrains the awaited Task<T> child and ResumeValue to the same canonical completion identity. Resume blocks have explicit suspension ownership: they cannot be entry or ordinary branch targets, contain exactly one leading ResumeValue, and accept multiple suspension owners only with identical completions.

Evidence: `docs/plan/evidence/cpp-exact-await-shared-resume-2026-10-05/`. Native ReleaseFast/eager regression exited zero with 20 complete-source catalogue admission/codec invocations, stable 906 inputs, unchanged 44 Rust/Cargo files, reaped child and retired process group. Both read-only reviews approved after shared-resume positive and negative coverage was added. The initial await acquisition remains separately retained.

Disposition: core checked-program validation, protecting backend/automation task results and providing explicit agent-verifiable control and type contracts. Complexity is a bounded resume-owner table and Task child constraints within the shared propagation owner. This qualifies construction/codec validation only. Scalar/internal-helper completeness, artifact authority, immutable decoded publication, shared build/run and full product cutover remain pending. No fresh performance or five-strategy product acceptance is claimed.

## Measured primitive identity gap in source fixtures

Evidence: `docs/plan/evidence/cpp-source-type-inventory-fixed-2026-10-05/`. Twenty complete-source regression invocations pass construction/codec admission but leave 83 defined SSA results and 11 participating local slots without exact canonical identities (12 total unresolved locals, including one unused). Producers comprise 28 IntConstant, 11 AddInt, 11 LessThanInt, 22 LoadLocal and 11 integer ArrayPrimitive results. Counts are accumulated fixture occurrences, not full application coverage or performance attribution.

The corrected diagnostic passed Native ReleaseFast/eager regression with stable 906 inputs, unchanged 44 Rust/Cargo files, child reaping and group retirement. Both reviews approved after fixing diagnostic store-sentinel indexing; the aborted generation is retained separately. This selects primitive instruction constraints as the next owning admission task. No wider product acceptance or fresh performance conclusion follows from these counts.

### Primitive instruction constraints selected from the inventory

The fixture inventory identifies generated primitive operations, not aggregate declarations, as the remaining observed exact-identity gap. Extend the existing constraint owner: integer arithmetic joins operands and result, integer comparisons join operands and constrain their Boolean result, and Boolean operations preserve Boolean identity. Constants, array length/index values and branch conditions impose primitive-kind constraints. Internal integer helpers preserve the same exact integer identity across arguments and completion.

The mechanism follows the explicit operand-type discipline in [LLVM integer arithmetic](https://llvm.org/docs/LangRef.html#add-instruction): representation alone does not replace instruction type relationships. VJ retains its own canonical graph and runtime arithmetic/error semantics; this does not adopt LLVM overflow or undefined-behavior rules. The source graph captures VJ INT as I64, while transport storage admits several integer widths. A unique canonical primitive candidate may seed an otherwise unbound component only after all source/flow anchors and equality constraints are collected. Multiple candidates remain unresolved unless context selects one. Final kind checks occur after pending callable/aggregate propagation. No arbitrary choice of integer width or fabricated missing graph node is allowed.

Acceptance: same-storage integer-width substitutions reject, contextual arithmetic infers only a consistent identity, ambiguous unanchored integer expressions remain construction data, and the identical 20 source invocations have no unresolved defined results or participating local slots. One unused local may remain unresolved; this is not permission to publish required unknowns. This change remains core artifact validation, with bounded primitive constraints added to the existing sparse owner. It benefits backend/automation correctness and agent-verifiable arithmetic contracts without a language feature or standard-library expansion. Final decoded publication and five-product acceptance remain separate.

Primitive initial regression checkpoint: `docs/plan/evidence/cpp-exact-primitive-types-2026-10-05/` passed with 20 source invocations, stable 906 inputs and unchanged Rust/Cargo files. Defined unresolved results decreased from 83 to 7; participating unresolved locals decreased from 11 to zero. All seven remaining results are generated LessThanInt Boolean completions. This is type-admission coverage, not a speedup.

The source graph discovers source-expression and declaration types before CFG lowering. Generated loop comparisons can require Boolean even when no source expression has Boolean type. Primitive admission cannot invent a graph node or treat matching storage as its identity. Fix this at the compiler graph owner: include the supported generated scalar types (VJ Int/I64 and Bool/I1) in source graph capture, alongside source-discovered signatures. Canonicalization merges duplicates. These are ordinary compiler builtin type dependencies, not per-workload exceptions. String expressions already carry source-discovered types. An alternate graph mutation during decoding is rejected because it would fabricate missing artifact metadata. Keep missing decoded types unresolved until final required-value admission rejects them.

## Exact primitive and generated type-root checkpoint

Evidence: `docs/plan/evidence/cpp-exact-primitive-source-roots-2026-10-05/`. Native ReleaseFast/eager regression exited zero with 20 complete-source admission/codec invocations. Defined unresolved SSA results decreased from 83 to zero and participating unresolved local slots from 11 to zero in the identical fixture group. One unused slot remains unbound. Counts reflect fixture coverage, not distinct applications or performance costs.

Arithmetic constrains exact integer operand/result equality, comparisons authenticate Boolean results, and constants/Boolean operations/branches/array indices and lengths impose primitive kind relationships. Direct integer helpers share exact argument/result identity. Context selects among multiple integer candidates; ambiguous unknowns remain construction data. The source graph now includes generated Int/Bool dependencies before capture, closing the seven Boolean comparison results still unresolved in the initial constraint generation. No decoder fabricates missing types.

All 906 acquisition inputs were stable, all 44 Rust/Cargo files unchanged and build processes retired. Both read-only reviews approved including expanded string/branch/array coverage and source-root lifetimes. Disposition: core compiler/artifact correctness for backend/automation data flow and explicit agent-verifiable constraints. Complexity is bounded primitive constraints and two compiler builtin roots using existing canonicalization. Full product helper-callable coverage, host/source authority, required-type publication admission, immutable decoded publication and shared build/run remain pending. No new performance or wider five-strategy acceptance is claimed.

### Required identity completeness at shared admission

Replace permissive complete-table admission with a required-value completeness gate after canonical constraints resolve. Every defined nonvoid SSA result, parameter value/local, captured local, loaded/stored local and control/return/suspend value must have a nonzero resolved canonical identity. Unused holes/slots may remain zero; they carry no published execution obligation. Structural, scalar, dominance, initialization and exact-transfer gates precede this check. Failure identifies function and value/slot, discards the whole candidate and occurs before runtime binding or user effects.

The shared `admit_program_cfg` owner applies this rule to table encoding/decoding and source product publication. Do not add a relaxed product selector or invent missing identities. Lower-level relation tests can still inspect unresolved construction components; their results are not complete-table admission. Add the source product call before immutable publication and record its distinct startup phase. This unifies admission obligations without asserting artifact provenance/envelope authority is finished. Revalidate representative ordinary source workloads after integration; partial fixture acceptance alone does not qualify the product. Core placement supports verifiable backend/automation products, with linear required-slot inspection over already admitted functions.

## Shared required-type gate and real product failure

The composed CFG owner now rejects missing canonical identities on defined results, parameters, captured/loaded/stored locals and control/return/suspend values; unused capacity holes may remain zero. Encoding, decoding and ordinary C++ source publication invoke the same required-type admission. Source publication checks before immutable ownership/runtime binding and records `cpp.checked-program-admission` separately. Both read-only source reviews approved, including closure-source completeness coverage.

Evidence: `docs/plan/evidence/cpp-required-types-producer-retry-1-2026-10-05/`. Frontend regression and Native product build passed with stable 10023 inputs and unchanged 44 Rust/Cargo files; ordinary nominalEntry source execution failed before effects at function 3/SSA 34, HostFunctionId opcode 14 for variant Construct module 12/operation 1. Every process group retired. This is an unresolved product defect, not product acceptance or performance progress. The remaining fixture/workload cases did not run. Earlier malformed-command and interrupted-prefix acquisitions remain retained and separately classified.

Root: a direct runtime call already encodes its host identity, but the compiler also emits a synthetic callable SSA token without a source-language function signature. Current validators/runtime additionally consume that duplicate target representation. The selected design at `docs/design/vj-cpp-direct-host-call-contract-2026-10-05.md` removes it uniformly from direct host calls while preserving typed first-class/indirect host functions. Producer/admission/liveness and all five execution strategies must migrate together. No unresolved-type bypass or decoder-invented signature is selected.

Current-generation source-product acceptance is failed; new startup/throughput/p95/CPU/memory comparisons remain unknown until correctness is restored and reacquired. Prior qualified source generations still establish that C++ has been effective; Rust fallback remains disabled. Artifact host/source authority, immutable decoded publication, shared build/run and final five-product/default acceptance remain pending.
