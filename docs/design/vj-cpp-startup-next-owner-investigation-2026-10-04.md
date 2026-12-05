# Historical startup-owner investigation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Source findings and cutover gates recorded for the 2026-10-04 product generation. Use the [current architecture map](vj-current-architecture-2026-11-09.md) for current product routing.


A subsequent [unchanged native owner census](vj-cpp-semantic-startup-owner-results-2026-10-04.md)
validates five processes and 600,000 responses. It measures complete validation
at 4.348 ms median, with type checking 2.528 ms and listener checks 1.167 ms nested
inside it; the outer semantic scope includes dependency discovery and publication.
Its timings are diagnostic and policy-specific, and do not supersede scored data.
This further attribution narrows potential startup changes and prevents treating
the full outer semantic interval as removable body-checking cost.

## Evidence and generation boundaries

### Reassessment of the historical 44/75/6 ms trace

The historical trace cannot be the current replacement target. The ordinary C++
source product now checks the retained module graph, lowers checked declarations
directly to typed CFG, and admits that program to the selected execution policy.
The general-IR generation owner from the older trace is absent. The direct
first-tier compiler also emits machine code without first-tier LLVM IR, object
generation or ORC publication. An optimizing tier may still use LLVM; these are
different owners.

The current uninstrumented public-read cohorts have median paired first-response
ratios of 0.705325–0.831610 against Node/Express across the five policies. These
are fixed-application cold-source results, not proof about every VJ application,
warm artifacts or other platforms. The write p95 failure remains unresolved.
Further startup work must target remaining costs rather than reimplementing an
already removed pipeline.

Reading the existing five accepted native diagnostic records gives imported-module
parse sums of 3.915, 4.495, 4.149, 4.253 and 4.227 ms: median 4.227 ms for 53
canonical modules and 222,339 source bytes in each process. Parsing is nested
inside module load, which is nested inside graph discovery. Path resolution is
also nested in graph discovery and has median 2.689825 ms. These are rounded,
instrumented wall observations, not comparative gains or exclusive CPU costs.
The parse scope includes parser-session creation and parsing; it does not isolate
lexing, grammar initialization or token/AST allocation. The current parser source
uses `vj_grammar_shared()`; reconstructing the grammar for every module is no
longer its production design.

The next startup decision therefore requires attribution of file reading, source
copying, allocation and module registration inside module load, and of inference,
type identity conversion and publication inside dependency checking. Neither a
wholesale parser rewrite nor another shared-builtin table is selected without
evidence that it removes a substantial remaining cost. Complete validation of
uncalled bodies before effects remains mandatory.

The five accepted application diagnostics in
`../plan/evidence/cpp-direct-continuation-owner-2026-10-03/accepted-diagnostic-replay.json`
refer to the archived 7,710-input generation before four unused files were retired.
They validate real application behavior and code/source lifecycle, but are
instrumented observations and are excluded from comparative scores. The rebuilt
7,706-input generation has completed its separate uninstrumented matrix and
independent replay. [Dated results report; acquisition unavailable](vj-cpp-direct-code-owner-five-policy-results-2026-10-04.md)
retain the AOT write p95 failure; the archived diagnostic timings remain
generation-specific.

| Observed owner | Median wall time | Interpretation |
| --- | ---: | --- |
| Complete semantic analysis | 18.195 ms | Largest listed startup owner; not proof of unnecessary work |
| Checked program lowering | 5.110 ms | Direct checked-source lowering; historical general IR is absent |
| Scheduler setup | 9.100 ms | Includes runtime admission; not an exclusive scheduler CPU cost |
| Direct catalog preparation | 5.698416 ms | Nested in runtime admission |
| Native emission | 4.366042 ms | Nested in catalog preparation |
| Code-memory admission | 1.291375 ms | Nested in catalog preparation |

Do not sum overlapping intervals or infer CPU shares from these wall observations.
The prior 44/75/6 ms semantic/general-IR/CFG trace does not describe this generation.

Five module diagnostics observe 53 canonical modules and 171 edges, with 53 parse
records and 159 distinct module/pass records per process. That rules out duplicate
module parsing in these observations; it does not establish inner AST traversal
multiplicity. Rounded diagnostic medians locate graph discovery at 9.134 ms and
dependency-first check/publication at 8.557 ms. Resolution is nested in discovery
(2.356432 ms); compiler-host publication is nested in type resolution (54 calls,
1.869368 ms). These are candidate boundaries, not independent savings.

## Current source responsibilities

- `src/main.cpp`, `run_prepare_source_interfaces_before_entry`: canonical module
  discovery, retained parsed ASTs, dependency resolution and Kahn dependency order.
- `src/module/module.cpp`, `module_loader_analyze_parsed_source`: each module
  creates a type context, semantic analyzer, builtins and macro declarations, then
  checks and publishes its interface.
- `src/semantic/semantic_analyzer.cpp`: declaration collection, signature/type
  resolution, compiler-host publication and complete body validation. The C++
  product excludes the legacy preliminary body-resolution walk. A separate
  `semantic_infer_named_function_param_types` still scans named function bodies
  and global initializers to infer parameter types from calls. Its exclusive cost
  and overlap with later validation are not measured; it belongs in the next
  traversal census. Eliminating that pass requires an explicit function-signature
  contract, not simply suppressing checks.
- `engine/cpp/include/vj/checked_source_program.hpp`: executable lowering consumes
  the admitted graph, canonical checked declarations and recorded semantic facts.
  It does not rediscover filesystem imports.

Module-local contexts and builtin registration are confirmed designs; their
exclusive cost, allocation volume and identity-conversion cost remain unknown.
They must not be called the root cause of the full 18 ms without that attribution.
The existing five accepted child logs contain 53 imported-module setup records
per run. Summing their rounded builtin-registration intervals within each run
gives a median of 0.278 ms. This measured setup portion cannot explain the
18 ms owner; entry setup and costs outside the logged scopes are not included.
A shared universe may improve identity and maintenance, but builtin registration
alone is not a supported primary performance target.

## Mature mechanisms and candidate designs

[Go's universe owner](https://go.dev/src/go/types/universe.go) constructs predeclared
objects and basic type identities in a shared outer scope. Its
[checker](https://go.dev/src/go/types/check.go) separates package checking state
from universe identities. A VJ candidate is one compilation-session type universe
with module-local lexical scopes and declared host capabilities. It could eliminate
repeated immutable setup and type reconstruction. Its risks are mutable type
completion, generic instantiation ownership, alias cycles and imported nominal
identity. An immutable shared table alone cannot solve those obligations.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) reuses processed language facts for
fast first-tier compilation without an optimization IR. VJ's accepted direct
owner already adopts that boundary. The next candidate is a single authoritative
record of inferred expression types and resolved bindings, consumed by lowering
without reinference. Source inspection must first identify any actual replay;
fusing checking and lowering without that evidence would add risk without a
quantified benefit.

A third candidate is a session-owned module identity graph with a resolver output
consumed by checking and lowering. Canonical parsing and dependency ordering are
already present. The remaining question is whether repeated path/package probes
and import publication dominate graph cost, not whether replacing map containers
looks attractive. Normal package and filesystem correctness must remain intact.

## Next measurement and decision contract

1. Measure exclusive setup, parsing, filesystem/package resolution, declaration
   publication, body inference/validation and checked lowering in real application
   startup. Record allocation counts/bytes and canonical type/binding identities.
2. Count actual visits or conversions at relevant owners, with their purpose and
   caller; distinguish required passes from repeated semantic work.
3. Quantify each candidate's removable cost and compare it with the measured total.
   Inspect representative call stacks when counters cannot explain the difference.
4. Select the largest supported cause and write ownership, lifetime, type-completion,
   failure, import-cycle and before-effects invariants before implementation.
5. Replace its production owner, pass complete uncalled-body/import/re-export/type
   and lifecycle gates, then rerun ordinary uninstrumented paired application
   startup and sustained workloads. Remove the replaced production path.

No expected percentage saving is assigned yet. Warm valid-artifact startup,
CPU-heavy values, broader application semantics and other platforms remain
unqualified. Startup improvements do not establish request CPU improvements.

## Newly qualified runtime variance gate

The post-retirement five-policy matrix independently replays, but AOT category-edit
round 10 fails p95 at 22.904917 ms versus Node 8.877875 ms (2.580000x).
Measured process CPU stays within the prior nine-round range while load wall time
rises to 4,626.070750 ms. The scored capture has no per-request server/client
timeline, so it cannot distinguish I/O wait, OS scheduling or client stalls.
Retain that failure. Fresh equivalent diagnostic captures now reproduce similar
long tails in two native processes. They localize a low-CPU write-worker wall wait
and exclusive connection lease queue amplification; the underlying syscall and
the original process's cause remain unknown. See the
[write ownership investigation](vj-cpp-write-latency-variance-root-ownership-2026-10-04.md).
This supplies a concrete runtime probe boundary. It neither explains the semantic
startup cost nor justifies implementing an unmeasured frontend hypothesis.

A subsequent [external syscall capture](vj-cpp-write-syscall-boundary-results-2026-10-04.md)
locates several new long worker intervals mostly inside synchronization/positioned
writes, while one 112.565 ms native job retains 112.245 ms unexplained wall outside
those hooks. Further attribution must include other VFS operations and observer
bookkeeping. The original scored outlier remains unproven; no new performance
score or production fix follows from this capture.

An expanded [file-lifecycle capture](vj-cpp-write-file-lifecycle-results-2026-10-04.md)
identifies journal unlink as 52.189 ms of one 75.801 ms write task and retains
48.249 ms residual in another task. Source inspection identifies a missing
parent-directory fsync boundary in the regular-file-only observer. Measure that
boundary next without declaring any older residual explained or changing the
startup design from runtime evidence. No product performance gain is claimed.

The [directory-inclusive follow-up](vj-cpp-write-directory-sync-results-2026-10-04.md)
finds directory sync at most 0.018 ms in its new VJ processes; it does not explain
their long worker intervals or older residuals. File sync/write still dominates
four new DbExecuteOrNull jobs. The next persistence candidate is FULL-sync WAL
with explicit connection/checkpoint/shutdown ownership and equivalent Node
configuration; no product fix or startup conclusion follows from this diagnosis.

## C++ warm-artifact path audit

Current source inspection confirms an implementation gap beyond the missing warm-start measurement. In `src/main.cpp`, the selected C++ product explicitly rejects legacy bytecode and startup-image inputs. Its checked-source branch calls `vj_cpp_product_run` after complete semantic admission and returns before the legacy bytecode generation and cache publication owner. The C++ runner and product-option owner do not implement a checked-CFG artifact admission/publication mechanism. Existing legacy cache or image evidence therefore cannot qualify warm-artifact startup for any of the five C++ policies.

The current thirty-cohort storage comparison measures cold-source execution with source caching disabled. Repeating that source command without an admitted C++ artifact would still not establish the requested valid-artifact hot-start result. This is an unimplemented product capability, not a measured warm-start regression or an explanation of the current cold-source cost.

A future artifact owner must preserve the complete before-effects semantic contract, identify the transitive source/package graph and compiler/runtime contract, reject stale or incompatible artifacts, and reconstruct typed program ownership without serialized process pointers. It must be part of the ordinary product command and shared by the five execution policies. Reusing legacy prepared images through an adapter or adding a benchmark-only loader would violate the replacement boundary. No artifact format or implementation is selected by this audit; design and implementation must follow the current complete equivalent comparison and its remaining failures.

## Default-build transition boundary

`build/options.zig` still defaults `cpp-solution` to `legacy`. Each retained comparison product explicitly selects one of the five C++ strategies at build time and executes its ordinary source command; no runtime benchmark-only backend selector is used. Those results do not prove that the repository default build, installed CLI, or release packages have switched owners. Selecting and qualifying the default product, then retiring the replaced legacy execution path after the required semantic and benchmark gates, remains a separate integration obligation. This audit does not change build defaults while the current measured inputs are frozen.

### Default and installed product propagation audit

Status: source inspection during the fixed three-profile comparison; no build,
installer, or release change has been executed in this audit.

`Makefile` routes ordinary build and release targets through the guarded build
entry point without selecting a C++ execution strategy. They therefore inherit
`build/options.zig`'s current `legacy` default. Explicit retained comparison
products use their recorded `-Dcpp-solution` flags and are a different ownership
boundary from that default.

`build/release.zig`'s outer release steps construct nested `zig build` commands
with ReleaseFast, single-file runtime linkage, release subpath, and target
arguments. That command construction does not forward `context.base.cpp_solution`.
An explicitly selected parent strategy is therefore not propagated through this
release child owner; the child uses its own current default. This is a source
contract finding, not a release execution result or a latency attribution.

The repo-local installers at `scripts/distribution/install-local.sh` and
`scripts/distribution/install.sh` select an explicit artifact root, enforce
symlink ownership, and compare the installed binary's first `--version` line
with the chosen product. They do not use execution-strategy identity as an
installation acceptance condition. Matching language versions cannot prove
matching backends. The selected C++ CLI already provides the pre-initialization
`build-info` command with schema `vj-build-info/v1` and `executionSolution`;
the benchmark uses this field to reject a mismatched product.

A default-product transition must propagate the selected strategy through the
nested release owner, verify the actual installed/resolved product identity,
and run ordinary source correctness and equivalent workloads against that exact
binary. A strategy label or successful version probe alone is insufficient.
Unsupported targets or build profiles must remain explicit failures until their
replacement is qualified; silently publishing a legacy child would defeat the
transition. Product selection and source retirement still require the complete
comparison and relevant semantic/lifecycle gates. No Rust implementation or
installation is changed by this finding.

### Release selection propagation repair (2026-10-04)

The nested release invocation now forwards the parent's validated
`cpp-solution` and `cpp-ir-startup` values. This supersedes the missing-argument
source finding above. The repository default remains `legacy`; this repair
preserves an explicitly selected owner and does not select the production owner.

The production graph probe in `build/release_selection_test.zig` invokes the
actual `release.addSteps` owner and inspects all four release child commands,
their exact argument counts, target triples, release-all dependencies and
candidate matrix membership. Native, Linux x86_64 and Linux ARM64 outer targets
passed 33 valid configuration checks; three legacy/reachable configurations were
rejected by the official option parser as required. A source copy with only the
two forwarding statements removed failed the same probe on the missing strategy
argument. No release compilation or product execution occurs in this probe.

Evidence: `docs/plan/evidence/cpp-release-selection-propagation-20261004T144942/`.
The verification record authenticates the source before and after the checks and
retains each command's stdout, stderr and exit status. An independent code review
approved the final graph probe. Published performance evidence remains unchanged.
Packaged binary identity, installation, execution and benchmark qualification
remain pending.

This build-layer change helps backend and automation users receive the execution
owner they selected, makes release identity easier for agents to verify, and adds
no language or runtime feature. Its complexity cost is two forwarded arguments
and a graph-only regression check. It does not establish a startup or throughput
improvement.

### Required final state: production product cutover

The user confirmed that a successful strategy comparison must lead to a complete
production product transition. Passing explicit experimental build strategies is
an intermediate acceptance step. It does not satisfy the final product state.

The cutover must establish all of the following with evidence for the same
selected implementation and declared production support scope:

1. The default guarded build selects the accepted C++ execution owner. The five
   comparison strategies remain identifiable by their real build flags; their
   individual mechanisms and results must remain documented.
2. Ordinary `vj run app.vj` uses the replacement ownership pipeline, complete
   transitive static checking before effects, and normal runtime lifecycle. No
   benchmark selector or prepared-only entry point qualifies this condition.
3. Repo-local installation and the actual PATH-resolved CLI verify the selected
   execution identity and run representative source applications successfully.
4. Nested release builds propagate execution selection; staged and packaged
   binaries, dependencies, and manifests identify the actual accepted product.
   A matching version number or parent build option is insufficient proof.
5. Cold-source and valid-artifact startup are measured separately, with equivalent
   Node comparisons and normal application connection/durability work. Current
   source scores cannot substitute for the missing artifact capability.
6. Semantic, value, error, task and resource-release behavior, supported public
   command surfaces, and declared production targets have applicable acceptance
   evidence. Unsupported scopes cannot silently execute the retired owner or be
   reported as a complete supported-product cutover.
7. Replaced production execution selectors, owners and adapters are removed after
   the replacement passes its relevant gates. Historical evidence and fixtures
   remain records; they must not select production execution.
8. Repeat equivalent startup and sustained workloads on the actual default,
   installed and packaged products, retain every failed metric, and update the
   quantitative progress record. Report unresolved product gates explicitly.

The current three-profile acquisition is still an intermediate fixed-generation
comparison. Its completion is required before changing its pinned source and
product inputs. Neither this requirement record nor a successful scoped matrix
announces production completion or authorizes Rust changes.

### Remaining public execution owner: interactive CLI

Status: source-audited dispatch and implementation, not an interactive execution
test or a measured contribution to ordinary HTTP startup.

`src/main.cpp` routes both no-argument startup and the explicit `repl` command
to `repl_init` and `repl_run` outside the selected source-run C++ branch. The
existing `src/repl/repl.cpp::repl_execute_compiled` constructs a general IR module,
emits bytecode, creates a `VjVM`, loads the bytecode and runs that VM. Its input
checking does not change this execution ownership. The selected C++ HTTP product
benchmark cannot qualify that interactive path.

Changing the default `cpp-solution` alone therefore cannot prove complete public
execution-owner retirement. Interactive commands need an explicit replacement
or public-surface retirement decision and its semantic/lifecycle acceptance;
they cannot remain an implicit legacy execution fallback in the final product.
Interactive state, initialization, task lifetime and resource shutdown require
an owning design before implementing the change. Debug dispatch also remains a
separate public command requiring owner inspection and qualification; this audit
does not infer its implementation from the REPL finding.

This is a product cutover gap. It is not evidence that the REPL explains HTTP
request CPU or the scored cold-source startup interval. Preserve those evidence
boundaries while planning deletion of the replaced production owners.
