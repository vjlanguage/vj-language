# C++ product owner cutover

Status: source audit and executable reproduction completed; replacement design
proposed below. No default switch or full product acceptance is claimed.

## Confirmed product mismatch

The exact Native product from the qualified five-strategy acquisition reports
`cpp-native-baseline`, eager, ReleaseFast, macOS ARM64. Its ordinary
`build --no-cache --emit bytecode entryProbe.vj -o entryProbe.vjbc` exits 0.
Its subsequent `run entryProbe.vjbc` exits 1 because the emitted artifact belongs
to the legacy bytecode contract. Every command has a completed ownership receipt.

Evidence: `docs/plan/evidence/cpp-product-entry-audit-2026-10-04/commands.json`,
`product.json`, logs, retained input/output and `authentication.json`.
This tiny fixture reproduces a correctness/integration mismatch; it supplies no
startup or throughput conclusion.

| Entry | Current owner | Evidence | Cutover gate |
| --- | --- | --- | --- |
| Explicit C++ source run | Checked source CFG and selected C++ backend | `src/main.cpp` calls `vj_cpp_product_run`; qualified fixed workload | Broader source/lifecycle contracts |
| Default build selection | Legacy | `build/options.zig`, default `legacy` | Switch only after required entry gates |
| No arguments / repl | Legacy IR, bytecode and VM | `src/repl/repl.cpp`, `repl_execute_compiled` | New interactive compilation and runtime owner |
| Build/release | Legacy IR and artifact/native generation | `src/main.cpp`, per-file `all_irb`, bytecode emitter | Same checked program contract as source run |
| Explicit bytecode/image run | Rejected by C++ product | Fresh Native build/run reproduction | C++ artifact writer, reader and admission |
| Debug/debug-server | Legacy diagnostics runtime and VM | `diagnostics_runtime_session.cpp`, launch and compile/load | Checked program locations and selected-engine execution control |

These are independent remaining gates. Source-run performance does not qualify
REPL, artifacts, debugging, packaging or default routing.

## Owning architectural problem

The product still has separate compilation/execution owners per command.
Changing the build default would expose this mismatch to every default user.
Redirecting a command to an old VM would preserve the split. Neither completes
replacement.

The pre-instance generation had an additional representation boundary:
`CheckedSourceProgram` owned `ValueStore`, bound aggregate layouts/literals during
lowering and rewrote execution views. The instance-generation split below removed
that coupling. Runtime views still cannot be dumped as a portable artifact. This
is an ownership/integration finding, not a measured performance bottleneck.

## Selected direction and mature mechanisms

Separate immutable checked program data from runtime instantiation, with one
compilation service used by run, build, interactive evaluation and debugging.
Use IDs and bounded tables for persistent identities; reserve pointers and bound
runtime values for the instantiated owner.

Swift distinguishes compiler-state serialization, including semantic/SIL state,
from later LLVM generation. Its [serialization design](https://github.com/swiftlang/swift/blob/main/docs/Serialization.md)
provides a model for explicit format versions and compatibility checks. VJ should
adopt that separation, not Swift's entire format or AST feature set. The cost is
a writer/reader and verifier that must evolve together with language contracts.

LLVM ORC uses separately owned modules, execution namespaces and removable resource
groups. Its [ORC design](https://llvm.org/docs/ORCv2.html) motivates explicit code
resource ownership and safe retirement. VJ should apply this principle across all
five backends; ORC is relevant to native backends but is not the universal runtime
or a substitute for language value/resource ownership.

## Boundaries and invariants

- Compilation session owns source buffers, AST arenas, semantic declarations and
  the complete transitive static-import graph. All bodies pass checks before any
  user effect. Failure publishes diagnostics and no executable generation.
- Checked program data owns functions, instruction operands, type/layout graphs,
  literal descriptions, capture/global/initializer tables, host signatures and
  source locations. IDs are stable within a generation. No AST, Symbol, ValueStore,
  host address, OS handle or executable-code pointer enters persistent data.
- Artifact publication writes a versioned, bounded representation plus target,
  language/compiler/runtime/host-contract identities and source provenance. The
  reader checks lengths, references, control flow, signatures and resource limits
  before allocating runtime state. Corrupt or incompatible data cannot execute.
- Runtime instance owns values, bound literals/layouts, globals, tasks, host
  resources and backend code. It borrows a stable checked generation that outlives
  all frames, closures and pending tasks. Initializers execute exactly once per
  instance, after successful admission and instantiation.
- Backend selection changes execution strategy, not semantic validation or host
  contracts. All five build flags remain independently identifiable and tested.
- Retirement stops entry, cancels/joins owned work, releases host resources and
  active frames, then retires backend code and the program owner. Callbacks cannot
  outlive the instance. Partial construction unwinds its owned resources.
- Interactive publication is transactional for declarations/checking/code. Failed
  input preserves the previous admitted generation. Already performed external
  effects are not claimed to be rolled back. Retained values must never refer to
  retired type/layout/code identities; solve generation ownership before sessions.
- Debugging consumes checked source locations and selected-engine frames. It may
  choose a supported execution tier with an explicit diagnostic identity; it must
  not silently execute a legacy language/runtime.

## Implementation order and acceptance

1. Split runtime binding from checked program data. Existing ordinary source runs
   must keep semantics and all five strategy identities. Qualify closures, recursive
   types, literals, aggregates, globals/initializers, callbacks and failure cleanup.
   Reject any implementation that reintroduces a second semantic owner.
2. Add the checked artifact format and make build/run use the same compilation
   service. Test build-then-run parity, imported uncalled errors before effects,
   tampering, truncation, version/host mismatches and resource limits. Publish
   cold source and valid-artifact hot measurements separately.
3. Replace interactive and diagnostics execution with the shared program/instance
   owner. Qualify retained declarations and values, rejected input recovery,
   breakpoints/locals, cancellation and resource retirement with real sessions.
4. Qualify installed/package command routing and remove replaced production owners.
   Then switch the default to the qualified C++ strategy, and repeat ordinary
   product correctness and equivalent application benchmarks for that generation.

Native is the current candidate because its fixed read/write matrix has no single
metric-pair failure. This is not a universal backend ranking. Tiered/AOT write-tail
attribution remains a separate evidence-driven investigation. Rust and standard
library redesign remain outside this work. No speedup is predicted for the owner
split without measurement; its immediate acceptance is consistent product semantics
and build/run interoperability.

## First implementation checkpoint

The C++ source owner now captures a `CheckedAggregateLayoutPlan` containing
program-local IDs and descriptors without a ValueStore. It retains unbound
checked instruction tables and literal bytes. `CheckedProgramInstance` shares
const compilation ownership and creates its own fresh store, layout registrations,
constant roots and stable execution views. All selected product backends consume
those instantiated views through the same runner. Nonempty-store layout users
relocate the plan through the same binder; there is no second layout algorithm.

Native `test-cpp-frontend` passed after the split, including shared compilation
with two independent arenas, rejected foreign constants, frontend destruction,
retained views across move construction/assignment and unchanged source tables.
Release and ASan/UBSan value-store/literal tests passed, including occupied-store
and recursive layout binding. Source review found no remaining blocker in this
delta. Evidence: `cpp-checked-program-instance-2026-10-04/`.

Five actual products are being rebuilt and tested in
`cpp-checked-program-instance-products-2026-10-04/`; this checkpoint does not
qualify that pending acquisition or performance. Failed-allocation rollback,
shared-program multi-instance initializer behavior and concurrent instantiation
need explicit evidence before broader acceptance. Checked artifact publication,
REPL, diagnostics, package/default routing and complete cutover remain incomplete.

The disposition is a core compilation/runtime boundary change. It benefits backend
and automation applications by making build and run share one checked contract,
and gives agents one owner and one set of failure/lifetime invariants to inspect.
The complexity cost is an additional instance owner and retained layout descriptors;
there is no new language feature or standard-library API. The current binding IDs
are preserved by requiring a fresh store per program instance. Compiled descriptors
are captured once; runtime relocation is shared with existing store consumers.

### Five-product source gate completed

All five actual ReleaseFast products passed 60 fresh ordinary source cases after
the owner split. Four frontend syntax checks passed. Build-info queries confirmed
each distinct strategy, eager startup and the expected optimization; executable,
receipt and every packaged runtime input were authenticated. Frozen inventory
matched on completion. Evidence:
`cpp-checked-program-instance-products-2026-10-04/acceptance.json`.
The supplemental stdlib/driver/invalid-input checkpoint was acquired after Native
cases; it is not an acquisition-start or continuous source guard. Its timing and
unchanged final hashes are retained explicitly.

The fresh equivalent application acquisition is
`cpp-checked-program-instance-node-2026-10-04/`. It pins engine/stdlib in addition
to the prior workload inputs, and authenticates every runtime input around each
cohort. Ten cohorts and independent replay are required before publishing this
generation's performance. Acquisition is currently in progress.

### Checked artifact format design

[The checked artifact contract](vj-cpp-checked-artifact-contract-2026-10-04.md)
now defines persistent tables, explicit wire encoding, derived-layout reconstruction,
compatibility and source-producer trust boundaries, failure handling, shared
compiler publication and the required round-trip/product gates. This is a proposal,
not implemented artifact support. In particular, a payload digest or producer
completion flag cannot alone establish authenticated source equivalence.

## Fresh instance-generation performance qualification

The five-product matrix completed 100 alternating pairs and 13 million valid
responses; independent replay passed. Native, Typed, Tiered and AOT passed all
published individual thresholds in both fixed workloads. Trace persisted-edit
pair 6 failed throughput and p95. See
[the full measured publication](vj-cpp-instance-owner-five-strategy-performance-2026-10-04.md)
for absolute values, variation, confidence intervals and evidence limits.

This qualifies the fixed source-run generation, not checked artifact execution or
complete product cutover. The shared compiler publication and artifact reader/writer
remain proposed. REPL/debug and the build default still require owner replacement
and representative acceptance. No causal speedup is assigned to the instance split.

## Compiler publication implementation checkpoint

`vj_cpp_product_compile` now admits the complete semantic graph and publishes a
shared immutable `CheckedSourceProgram`. `vj_cpp_product_run` accepts that owner;
it no longer accepts or discovers a `SemanticAnalyzer` or entry symbol. The owning
ordinary source command releases its semantic analyzer, AST arena and source
buffer before calling runtime instantiation. The previous combined runner API was
replaced rather than kept as a compatibility route.

The change is implemented but fresh five-product acceptance is in progress in
`docs/plan/evidence/cpp-compiler-publication-2026-10-04/`. It does not implement
artifact writer/reader, release frontend owners for every command, or qualify a
performance change. Earlier instance-generation matrix results apply to their
frozen source/binaries, not this subsequent generation.

Disposition: shared compiler publication belongs in the core product boundary.
It supports backend/automation program reuse and makes generation/instance lifetime
more explicit for agents. Complexity cost is an explicit shared compilation owner
and two entry contracts; no language feature, standard-library API or Rust change
is introduced.

## Compiler publication five-product gate completed

All five actual selected ReleaseFast/eager products rebuilt and passed the fixed
60 ordinary source cases after frontend retirement. Four syntax checks passed;
all owned groups retired. Independent authentication checked required exits,
fixture invocations, retained receipts, runtime bytes and each actual build-info
flag. The source inventory and captured Rust/Cargo inventory are unchanged.
Evidence: `docs/plan/evidence/cpp-compiler-publication-2026-10-04/acceptance.json`.

This confirms the scoped publication/runtime boundary; broader language, artifact,
interactive/debug/default acceptance remains incomplete. Fresh equivalent source
performance acquisition is the next gate. No new performance result is claimed.

## Build producer source audit

The current `src/main.cpp` build branch uses fixed per-file `all_sa`, `all_asts`,
`all_loaders` and `all_irb` arrays, checks each CLI file through a separate semantic
analyzer, and creates legacy IR per selected code-generation module. This differs
from the selected source-run publication boundary, which admits the entry's checked
transitive static-import graph and publishes one immutable program generation.
These are implementation findings, not timing attribution.

Artifact integration must replace the selected build producer with the same source
compilation/admission owner as run. Independent per-file semantic tables or old IR
cannot serve as the persisted checked program's authority. The artifact writer only
consumes the complete published generation; instance/host setup remains outside
build publication. Legacy emission is not an adapter for the checked artifact.
This producer replacement is not yet implemented or accepted.

## Compiler publication fresh performance gate

The fresh ten-cohort, 100-pair, 13-million-response matrix passed independent
replay. Native, Typed, Tiered and Trace meet all published individual and median
thresholds in both fixed workloads. AOT persisted-edit pair 3 fails p95 (2.809x
Node); the failure is retained. See the
[full generation report](vj-cpp-compiler-publication-five-strategy-performance-2026-10-04.md)
for absolute values, variation, confidence intervals and limits.

This source-run evidence does not qualify artifact hot execution or full product
cutover. The remaining owning work is persistent nominal identity, validated
checked-program reader/writer and shared build/run production, followed by
interactive/debug/default gates. No matched causal speedup is attributed to
frontend retirement, and no Rust fallback is activated.

## Admission-generation five-product source checkpoint

The fresh retry `docs/plan/evidence/cpp-admission-product-matrix-retry-1-2026-10-04/acceptance.json` authenticates five ReleaseFast/eager C++ products, four syntax checks and 60 fixed ordinary source cases after the owned type/metadata/CFG admission changes. Actual strategy flags and all packaged runtime bytes were verified; source and Rust/Cargo inventories are unchanged. The initial failed build is retained in `cpp-admission-product-matrix-2026-10-04/`; missing cache inputs did not recur, but their deletion source remains unresolved.

Current performance ratios remain unknown pending the new equivalent acquisition. This checkpoint does not qualify complete artifacts, interactive/debug/default routing or broader language coverage. No Rust fallback is activated.

## Admission-generation fresh five-strategy performance

The fresh ten-cohort matrix completed 100 alternating pairs and 13 million valid responses. Independent replay passed and all command groups retired. [The generation report](../../docs/design/vj-cpp-admission-five-strategy-performance-2026-10-04.md) publishes absolute values, ten-run variation, deterministic paired confidence intervals and all five individual metric failures.

| Strategy | Read first-health ratio | Read throughput ratio | Read CPU/response ratio | Read peak-RSS ratio | Both fixed workloads and all individual gates |
| --- | ---: | ---: | ---: | ---: | --- |
| Native | 0.695 | 1.167 | 1.140 | 0.425 | Pass |
| Typed | 0.763 | 1.129 | 1.178 | 0.420 | Pass |
| Tiered | 0.754 | 1.244 | 1.129 | 0.763 | Pass |
| Trace | 0.746 | 1.116 | 1.173 | 0.443 | Fail: four edit p95 pairs, worst 4.856x |
| AOT | 0.859 | 1.189 | 1.117 | 0.474 | Fail: edit p95 pair 5, 2.675x |

Ratios are paired VJ/Node medians; throughput must be at least 0.5 and all published costs at most 2. Native, Typed and Tiered satisfy these fixed source workloads, so the C++ approach is effective and Rust fallback remains disabled. This does not establish complete language/product acceptance. Tail-latency root causes remain unknown; no timing-only causal attribution is made.

Evidence: `docs/plan/evidence/cpp-admission-node-comparison-2026-10-04/`. Exact products come from `cpp-admission-product-matrix-retry-1-2026-10-04`. Cold source and valid-artifact hot execution remain separate: the latter is unimplemented/unqualified. Build/release, interactive/debug/default owner cutover still require implementation and applicable gates. The next product integration work remains the shared checked artifact writer/reader and build/run owner; successful source metrics do not remove that requirement.
