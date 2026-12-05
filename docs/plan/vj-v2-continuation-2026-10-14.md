# VJ v2 continuation checkpoint

Date: 2026-10-14 (Asia/Singapore). Goal status: active.

## Continuity and evidence

Continue the existing performance and architecture work from Codex chat
`01a0d1c0-d19c-7c60-b0c1-79218f01b7cf`, rather than restarting its design.
The latest 22 turns were retrieved with `read_thread`. Their messages, turn IDs,
and annotation markers are retained in
[prior-thread-context.json](evidence/vj-v2-migration-baseline-20261014T073004Z/prior-thread-context.json) (unavailable).
Separate annotation bodies were not exposed by that interface. An annotation
index is local to its message; repeated `index="1"` markers must not be merged
into one annotation or treated as recovered annotation text.

The imported source snapshot is commit `2e0002f8f1e018e33992d91a2ffa6ffabedbc253`.
The original checkout remains `/Users/linkworld01/lab/vj`. Its Git history,
experimental data, and old build cache were deliberately excluded from the
clean migration, according to the retrieved user instructions. Do not import
those datasets wholesale. Consult specific old evidence read-only when needed.

## Accepted findings to carry forward

- The ordinary product uses the C++ component runtime. The historical five
  execution strategies must remain coordinated mechanisms over one checked
  package/runtime owner, rather than returning as independent backends.
- `.vjp` already persists execution tables, transfer types, layouts, frames,
  execution images, and package owners. Align the semantic typed product with
  this existing publication protocol; do not invent a second body format.
- The sealed package input identity is already connected to checked-package
  metadata. It fingerprints inputs and does not replace artifact authentication.
- Package admission rejects deferred-body policy. Admitted owners must share
  the package session, type context, symbol table, and checked program. Failure
  rolls back admission indexes. Package sealing requires certified summaries
  for every executable function and rejects summaries outside the owner graph.
- Prior evidence rejected duplicate entry semantic analysis and call-fact
  indexing as the principal source-cold root cause. The last source-cold
  attribution was approximately 27 ms for 19 serial dependency body validations.
  These are historical values, not measurements from this migrated checkout.
- The old adjacent-artifact fallback was caused by a stale manifest. Rebuilding
  through the normal product command restored reuse. Historical explicit
  artifact readiness was about 15.9 ms and adjacent-artifact readiness about
  24.5 ms; neither establishes current performance or Node.js parity.

Current source inspection confirms the package seal/body-summary checks in
`include/vj/package_compilation.hpp` and `src/module/package_compilation.cpp`.
Six selected core implementation/design files also match the original checkout
byte for byte; hashes and paths are retained in `source-continuity.json`.
The typed product still retains process-local module/analyzer pointers. A source
package typed owner is not yet a portable typed body product merely because
an execution artifact already exists.

## Fresh migrated-worktree validation

Evidence directory:
[`vj-v2-migration-baseline-20261014T073004Z`](evidence/vj-v2-migration-baseline-20261014T073004Z/) (unavailable).
It includes commands, result codes, input hashes, binary identity, build logs,
and the failed attempts. Build auto-pruning was disabled for this acquisition.

| Check | Current result | Evidence and limits |
| --- | --- | --- |
| ReleaseFast guarded build | Pass | `build-result.json`, `build-process.json`, `binary.json`; fresh migrated path |
| Component product owner | Pass | `owner.result.json`; structural owner check only |
| Compiler-owned module contract | Six cases pass | `module-contract.stdout.txt`; exact signatures, invalid uncalled bodies, nullable and numeric conversion boundaries |
| Captured HTTP middleware | Source/program pass | `http-middleware.result.json`; health and echo fixture, not full response equivalence or performance |
| VJ Blog GA | Pass | `blog-ga-final.result.json` and `blog-ga-final.stdout.txt`; includes invalidation, cycle rejection, clean runtime, artifact startup, schema, workers, host effects, HTTP, JWT, and Linux client build |
| Component product ReleaseFast | Interrupted after waiting | `component-product.result.json` exit 143; `component-product.sample.txt` records a condition-variable wait; not a passing regression |
| Component product ReleaseSafe | Pass | `component-product-safe.result.json`; matches the historical regression configuration; does not explain the ReleaseFast wait |

The first GA attempt lacked client dependencies. `npm ci` restored them from
the lockfile. The second reached the Linux client step but Docker was stopped.
Starting Docker and rerunning the complete script produced `vjblog GA gate: PASS`.
The Linux step builds the client; it does not validate a Linux VJ server runtime.

## Initial migrated-snapshot progress table (historical)

All performance values and Node.js ratios for this source/runtime generation
remain **unknown**. No new Node.js acquisition was run. Correctness results do
not establish the complete replacement gate or performance eligibility.

| Workload and package identity | Values / Node ratios | Evidence / confidence | Bottleneck and root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Express-shaped middleware fixture; source SHA in `inputs.json` | Ready, first response, throughput, p95, CPU, memory: unknown / unknown | Current source/program contract; high confidence for tested behavior | No fresh cost profile | Preserve one component package owner | Imported implementation runs | Unquantified | Focused correctness passes | Complete HTTP equivalence, source-cold/artifact measurements and ordinary tier behavior |
| `vjblog@1.0.0`, `api.vj`; manifest/source SHA in `inputs.json` | Ready, first response, throughput, p95, CPU, memory: unknown / unknown | Fresh full GA logs; high confidence within listed gate scope | Serial body validation is the historical source-cold attribution; current cost unmeasured | Connect typed semantic ownership to existing artifact protocol | Identity and body-owner checks implemented; durable typed ownership incomplete | Unquantified | Representative product gate passes | Reprofile source-cold and artifact startup independently; finish typed publication; complete replacement gate |
| Shared component tier/product contract; imported source revision | All performance values and ratios unknown | Fresh ReleaseSafe gate passes; ReleaseFast test wait sampled | Configuration-dependent test wait not yet attributed | Preserve shared ownership; diagnose the test before changing runtime behavior | Imported implementation; tested tier publication, retirement and product sessions | Unquantified | ReleaseSafe fixture passes | Ordinary workload tier behavior and complete replacement coverage; resolve ReleaseFast test wait |

## Initial work order (superseded by the checkpoints below)

1. Resolve the ReleaseFast component test configuration/wait; the historical
   ReleaseSafe configuration now passes in this checkout. Failure evidence is retained.
2. Trace the existing typed owner to `.vjp` publication, including deferred
   bodies and dependency identity, using the existing codec as the boundary.
3. Obtain fresh VJ-only source-cold and ordinary adjacent-artifact traces. Keep
   source validation cost separate from post-load runtime/listener setup.
4. Define invariants, lifetimes, failure/rollback behavior, invalidation, and
   acceptance before changing that boundary. Preserve complete checking of
   uncalled bodies before effects.
5. Reestablish the complete replacement correctness gate before any new Node.js
   comparison. A representative GA pass alone is insufficient.

The full original objective remains open. No completion percentage is assigned.

## ReleaseFast correctness-gate repair

The sampled wait is now attributed to the test owner, not runtime scheduling.
Zig's `-O3` configuration defines `NDEBUG`. The product regression performed
registry registration, tier promotion, socket setup, and fixture literal insertion
inside `assert` expressions. ReleaseFast removed those operations together with
their checks. In particular, the worker never entered an unregistered lowerer,
while the main thread waited indefinitely for its callback.

`component_product_session_test.cpp` and its JSON/HTTP fixture helpers now use
`VJ_TEST_REQUIRE`, which evaluates its expression once in every configuration
and aborts with a source location on failure. The callback-entry wait is bounded
at five seconds. The helper uses no C++ allocations, preserving allocation-failure
injection. Product compile flags and runtime behavior are unchanged.

Both ReleaseFast and ReleaseSafe component-product gates now pass. Enabling
the main test checks first exposed the fixture's missing literal insertion;
that intermediate failure is retained rather than hidden. A scoped C++ review
found no issues; clang-tidy and cppcheck were unavailable. See
[repair evidence](evidence/component-release-assertions-20261014T073743Z/) (unavailable).
This supersedes the open ReleaseFast test status in the earlier table.

## Fresh startup attribution

The [new acquisition](evidence/vj-v2-startup-attribution-20261014T074036Z/) (unavailable)
records the current runtime hash, entry hashes, commands, explicit environment,
response status/body/headers, and clean SIGTERM exit. Both lanes use the installed
stdlib semantic/execution packages. Source-cold disables adjacent artifacts and
the run cache; the checked-artifact lane executes the GA-produced `.vjbuild/api`.
Runtime directories are separate copies of one freshly migrated database fixture.

| Lane | Diagnostic internal listener trace | Main attributed phase | Acceptance |
| --- | ---: | --- | --- |
| Application source-cold | 63.337 ms | Dependency admission 27.958 ms; package discovery 9.723 ms; checked lowering 8.689 ms | One instrumented round only; Node ratio unknown |
| Explicit checked artifact | 17.853 ms | Artifact load 9.361 ms; component operation setup 4.313 ms; no semantic profile output | One instrumented round only; Node ratio unknown |

The health oracle checks HTTP 200, top-level `status`, and nested
`database.schema_ready` / `database.connected`. The first acquisition used an
incorrect top-level schema oracle and was rejected; its failure record remains
under `vj-v2-startup-attribution-20261014T074010Z`. No result is inferred from it.
An earlier stale-binary hash assertion also prevented launch; subsequent records
use a newly captured identity rather than attributing the old hash to a rebuild.

These traces corroborate the historical source-cold attribution. They do not
show repeated body checking in the artifact lane. The next architecture work
must improve complete source validation / typed publication and separately
attribute post-load operation setup, retaining the existing `.vjp` format owner.
Throughput, p95, CPU per validated response, memory, uncertainty, and every
Node.js ratio remain unknown for this acquisition.

## Indexed semantic publication checkpoint

The source publisher now retains stable fact and expression-structure positions
in its existing membership tables. It no longer reverse-scans the owning fact
vector or linearly searches expression structures on refresh. Ordinary expression
checking retains an initial registration and one final publication; the duplicate
intermediate final publication is removed. Function rechecking rebuilds compacted
fact positions, and analyzer/module reset paths clear the new index. Global facts
also receive complete snapshot refreshes through the same index.

The typed-body seal authenticates key/position agreement, with maintained tests
for missing entries, out-of-bounds positions, foreign keys and in-bounds aliasing.
There is no new AST cache, runtime selector, artifact format or execution owner.
The design, invariants, failure handling and primary-source research are in
[the source publication design](../design/vj-source-expression-publication-index-2026-10-14.md).
The Rust HIR owner/local-identity mechanism informed the local indexing boundary;
this change does not claim Rust metadata or incremental-compilation parity.

The first index-only experiment was inconclusive and overlapped a regression
build in its first rounds. It remains retained, not scored as a speedup. The
subsequent complete publisher cohort ran after compilation finished. Each cohort
has five VJ-only source-cold runs, identical application inputs and fixture data,
validated health responses and clean SIGTERM exit. Installed stdlib packages are
permitted; adjacent application artifacts and run caches are disabled.

| Diagnostic phase | Historical median (range), ms | Current median (range), ms | Interpretation |
| --- | --- | --- | --- |
| Dependency semantic admission | 25.657 (24.910–25.798) | 24.012 (23.432–24.934) | 1.645 ms lower median in these sequential cohorts |
| Checked program lowering | 8.237 (8.041–8.396) | 8.220 (7.867–8.366) | No meaningful observed change |
| Internal listener trace | 53.979 (53.234–59.499) | 53.382 (52.714–55.137) | End-to-end change remains near observed variability |

These are attribution measurements, not performance acceptance. The five runs
are not paired/interleaved runtime cohorts and provide limited uncertainty
evidence. Sample standard deviations and individual values are retained in
`source-validation-profiler-20261014T074249Z/cohort-comparison.json`.
The profiler's inclusive publication count is 13 samples at 1 ms each, counted
once per stack; the earlier 17 ms tally double-counted nested matching symbols.
The profiler killed its target at the recording limit, so its trace cannot
establish response or shutdown acceptance.

| Workload/package | Values and Node ratios | Evidence/confidence | Root cause | Decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VJ Blog 1.0.0 application source; exact hashes in cohort records | Diagnostic listener median 53.382 ms; throughput/p95/CPU/memory and all Node ratios unknown | Five VJ-only rounds; bounded confidence; raw traces and validated responses retained | Repeated linear fact/structure lookup and duplicate final publication | Replace membership sets with position indexes; retain one record owner and two-phase publication | Implemented and reviewed | Average O(1) refresh lookup; end-to-end benefit not established | Owner/conversion, middleware, both component configurations and full Blog GA pass | Complete replacement eligibility, sustained workloads and independent quantitative gates; remaining semantic validation cost |

Evidence: [profile and checks](evidence/source-validation-profiler-20261014T074249Z/) (unavailable),
[historical baseline cohort](evidence/source-expression-before-index-20261014T074548Z/) (unavailable),
[index-only experiment](evidence/source-expression-after-index-20261014T074745Z/) (unavailable),
[current cohort](evidence/source-expression-after-publisher-20261014T075019Z/) (unavailable).
No new Node.js comparison was run. The original objective remains active.

## Body-owned semantic publication checkpoint

Semantic facts and their key-to-position index now belong to each existing
function/global body summary. Rechecking replaces that body's storage and
certificate without compacting other bodies' facts. Execution summaries retain
their instance-local callable metadata and share the completed fact store;
typed sealing reads its span directly. The analyzer-wide facts, owner-position
table, compaction and gather vector are removed, including their setter/reset
wiring. This is a representation change behind the existing package and artifact
contract, not a second execution path.

The [design](../design/vj-body-owned-semantic-facts-2026-10-14.md) records the
comparison, invariants, source-generation lifetime, single-writer admission,
rechecking, failure handling and acceptance. The new active component regression
checks independent owners, shared snapshots and storage replacement. Compiler
owner, captured middleware, ReleaseFast/ReleaseSafe component and complete Blog
GA checks pass for the body-storage binary. Forward typed and inferred-return
source probes also pass. Review found no issues within its scope; static analyzers
were unavailable. The profiler has 17 inclusive publication samples at 1 ms,
but zero named clear-function samples: source inspection establishes compaction,
not a directly sampled clear-function cost. The recording kills its target at
the time limit and cannot prove graceful shutdown.

The [five-round cohort](evidence/source-expression-after-body-ownership-20261014T080810Z/) (unavailable)
validated health and clean shutdown in every round. Dependency admission was
29.553 ms median (21.962–40.026; sample standard deviation 7.326 ms); lowering
was 17.297 ms (9.763–22.006; SD 5.164 ms); internal listener trace was 73.044 ms
(55.938–194.421; SD 56.410 ms). This sequential cohort is too variable to
establish a causal performance benefit. Its values are retained in full,
including the slow first round. The following opcode repair changes the binary,
so these values become historical evidence for that generation.

An extra source probe exposed a separate correctness failure for a global
integer-to-float initializer. Integer globals and floating literal globals pass;
the conversion reached the CFG gate but its opcode was missing from the initial
admission list. The existing later check already validates Int input / Float
result. A new regression reproduced rejection before the repair. The correction
admits the existing opcode while preserving malformed operands/results,
out-of-range input and unknown-opcode rejection. The design records this boundary
and the positive/negative checks. Repair validation is recorded separately below.

Evidence: [body ownership, profile and gates](evidence/body-owned-facts-20261014T075533Z/) (unavailable).
Earlier failed probes remain retained. The initial combined probe used `var`,
then a corrected probe reached the global conversion failure; neither is counted
as a passing source contract. No new Node.js acquisition has been performed.

## Generation before expression registration (historical)

The opcode repair now passes both component configurations, ordinary source
global conversion and combined forward-inference/global probes, compiler-owner
contracts, captured source/program middleware and the complete Blog GA gate.
The current ReleaseFast CLI SHA-256 is
`fb6e012db5fc9d9769ffbb4ca4550b085808540fe6cd2215bf7890bcc346db15`.
The new acquisition verifies HTTP 200, JSON Content-Type, body status, connected
database/schema state and SIGTERM exit zero in all five rounds. Header lookup
is case-insensitive. An earlier acquisition used case-sensitive dictionary
lookup and failed its header oracle; its records are retained and not scored.

| Phase | Current values (median; range; sample SD), ms | Historical indexed publisher median, ms | Interpretation |
| --- | --- | ---: | --- |
| Dependency admission | 18.250; 17.330–18.628; 0.615 | 24.012 | Lower median in sequential cohorts; one generation includes an additional opcode correctness repair |
| Checked lowering | 8.332; 8.025–10.241; 0.881 | 8.220 | No established improvement |
| Internal listener trace | 47.140; 44.672–106.423; 26.615 | 53.382 | Large outlier; end-to-end benefit remains uncertain |

These attribution values are not application-ready acceptance metrics or a
Node comparison. The cohort keeps the full range rather than discarding its
slow round. Five sequential observations do not establish a controlled causal
speedup. Installed standard-library packages are ordinary product dependencies;
application adjacent artifacts and run caches are disabled in the source lane.

| Workload/package identity | Current values and Node ratios | Evidence and confidence | Confirmed cost/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VJ Blog 1.0.0; application and binary hashes in current cohort | Diagnostic listener median 47.140 ms; ready/first-response acceptance, throughput, p95, CPU, memory and all Node ratios unknown | Five validated VJ-only source rounds; limited confidence in end-to-end change; source diff and exact commands retained | Module-wide fact compaction/scan and lowering gathers were present; remaining dependency admission 18.250 ms | Own facts per body; share completed fact storage in execution summaries; keep existing typed seal/artifact | Implemented and reviewed | Body-local reset/finalization removes cross-body work; quantitative causal gain unconfirmed | Scoped gates and extra source probes pass | Complete replacement gate, artifact/startup cohorts, sustained ordinary-tier workloads and all independent Node thresholds |
| Shared scalar/product CFG contract; opcode 33 | Performance metrics and Node ratios unknown | Red/green regression, malformed operand/result/range/unknown checks and ordinary global source execution | Initial opcode list omitted IntToFloat despite existing scalar validation | Admit existing operation and retain strict validation | Implemented and reviewed | Correct valid global conversion; no performance claim | Both component configurations and full Blog GA pass | Full language/tier/effect acceptance beyond this boundary |

Evidence: [current cohort](evidence/source-expression-after-conversion-admission-20261014T081444Z/) (unavailable)
and [repair gates](evidence/body-owned-facts-20261014T075533Z/) (unavailable).
Next, profile this exact generation's remaining dependency admission and typed
publication cost before selecting another architecture change. Artifact startup
and operation setup still require separate current-generation attribution. The
goal remains active; this checkpoint does not authorize a Node comparison.

The [current-generation profiler](evidence/body-owned-facts-profile-20261014T081615Z/) (unavailable)
retains the raw recording, exported samples, resolved stacks, commands and
binary hash. It contains 60 running samples at 1 ms, including six publication
samples and thirteen validation-pass samples. Inclusive stacks overlap and must
not be added together. Allocation, type-set insertion, parsing and file I/O
remain visible; this short sample does not establish one new dominant design
defect. The target exits 54 because the recording limit kills it, so this
acquisition is diagnostic only. Its sampled time is not CPU per response.
Further architecture decisions require finer attribution of these remaining
owner/type-publication costs, not extrapolation from this single recording.

## Expression registration and completed publication checkpoint

Pre-check expression publication now registers stable body-local identity/order
and an incomplete structure slot. It creates no provisional fact store, literal
string, conversion vector or semantic root. Post-check publication fills that
same position, and contextual completion retains indexed refresh. The function
and global source owners, preorder/root identities, typed-body seal, package
boundary and artifact format remain shared. Completion-order fact records are
translated through the seal's existing identity maps.

The [design and primary-source comparison](../design/vj-expression-registration-publication-2026-10-14.md)
was written before implementation. Rust's owner/local IDs and LLVM's forward
block construction inform identity allocation before payload completion. Active
tests check duplicate registration, preorder/structure correspondence, absent
provisional fact storage and rejection of incomplete products. All listed
component, compiler-owner, middleware, combined inference/global-conversion and
complete Blog GA gates pass. C++ review found no scoped issues; static analyzers
were unavailable. Evidence is under
[expression-registration-20261014T082201Z](evidence/expression-registration-20261014T082201Z/) (unavailable).

Current CLI SHA-256:
`6d8935ac36ad0f06ed61c01dee8867202b1c7d187d23b031f108ea6468484f91`.
The [new acquisition](evidence/expression-registration-startup-20261014T082917Z/) (unavailable)
contains five source-cold and five explicit checked-artifact runs after builds
finished, using separate copies of one database fixture. Each response validates
status, JSON Content-Type, body status, schema/connection state, runtime root,
request ID, Content-Length and Cache-Control, followed by SIGTERM exit zero.
The artifact lane has no dependency-admission event; it cannot be mislabeled
as source-cold. It runs the GA-produced `.vjbuild/api`, not adjacent artifact
discovery via `api.vj`. An earlier acquisition treated a counter event as a
phase event and failed trace classification; it remains retained and unscored.

| Phase/lane | Median, ms | Range, ms | Sample SD, ms | Acceptance boundary |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 16.628 | 15.884–16.803 | 0.379 | Lower observed median than historical 18.250; sequential cohorts only |
| Source checked lowering | 8.166 | 7.594–8.553 | 0.401 | No established causal improvement |
| Source internal listener trace | 44.244 | 42.098–46.029 | 1.467 | Diagnostic, not complete application-ready acceptance |
| Explicit checked-artifact listener trace | 14.028 | 13.795–14.924 | 0.460 | Independent artifact startup diagnostic |
| Artifact load | 6.636 | Values retained in summary | Values retained in summary | Includes file read, digest and decoded publication; not semantic source admission |
| Artifact operation owner setup | 3.687 | Values retained in summary | Values retained in summary | Source counterpart median 0.228 ms; root investigation below |

All rounds, variation, exact runtime/artifact/application identities, commands,
explicit environment and source diff are retained. No Node comparison was run.
Application-ready/first-response acceptance, throughput, p95, CPU per validated
response, memory and all Node ratios remain unknown. The acquisition is a
startup attribution workload, not the full equivalent-application performance
gate or a full correctness certificate.

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed cost/root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VJ Blog 1.0.0 application source, current source and CLI hashes | Dependency 16.628 ms, internal listener 44.244 ms; all independent acceptance metrics/Node ratios unknown | Five source rounds; stable observed range; limited causal confidence | Pre-recursion semantic snapshots copied incomplete payloads and were then refreshed | Register identity first and publish completed payload into the same slot | Implemented/reviewed | Removes provisional copies; causal end-to-end improvement unproven | Scoped owner/lifecycle/product gates pass | Full replacement gate and sustained ordinary-tier equivalence |
| Same VJ Blog package; fresh GA checked artifact hash in identity record | Internal listener 14.028 ms, artifact load 6.636 ms, operation setup 3.687 ms; Node ratios unknown | Five artifact rounds with response/shutdown oracle | Operation construction reaches ComponentLiteralPool::create; it scans functions, copies the entire string snapshot into `body_strings` for each function, and eagerly creates per-function literals | Investigate one canonical program literal owner and uniform realization before implementation | Source traced; redesign not implemented | Unquantified; remove cross-function copies/eager unused literal cost only after authority checks are accounted for | Current artifact gate passes | Literal allocation/rooting/failure invariants, pre-effect literal validation, promotion/fallback coverage and new evidence |

The literal attribution comes from the constructor chain
`ComponentJobRuntime::create` → `ComponentJobOperations` →
`ComponentAggregateExecutor` → `ComponentLiteralPool::create`. It is not an
operation-plan materialization loop: aggregate scratch already grows on demand.
The literal pool also has a first-load fallback for deferred source bodies, so
source and artifact currently realize constants at different times. Fix this
owning representation rather than introducing an artifact-only selector or
discarding literal authority checks. The original goal remains active.

## Evidence identity correction

The expression-registration checkpoint above quotes the correctness-gate CLI
hash `6d8935ac36ad0f06ed61c01dee8867202b1c7d187d23b031f108ea6468484f91`.
The startup acquisition's own identity record instead authenticates
`0102c92e16b33c66770b183988f2655b3aa1f1811819db5369360906d2fa40fe`.
Use each record's exact hash; do not attribute the startup timings to the
gate binary hash or treat the two generations as byte-identical. The retained
source diff and commands support only the recorded scoped observations.

## Canonical lazy literals and collection delivery checkpoint

The runtime pool now uses canonical shape/program-literal keys across functions
and realizes a constant only on first use. Construction registers an empty root
without scanning every body or copying the string table per function. Map storage
is reserved before heap publication; failures remove the unpublished placeholder.
Demand is one managed entry on a miss and zero on a hit. UTF-8 is checked at
metadata ingestion. Literal plans advertise allocation instead of concealing
first-use allocation behind a nonallocating plan. This is runtime-core work for
backend/automation startup and a single identity/failure contract for agents.

Capacity regression uncovered two scheduler ownership defects. Inline probes
consumed the GC retry budget before collection, and inline children yielding an
Effect remained Running and unqueued. The quiescent collection boundary now
owns retry consumption. A child returns to Ready and its next turn delivers the
existing frame-owned Effect with zero executed steps before advancing; retirement
clears delivery state. The non-fused child regression reproduces the original
pending root within sixteen bounded turns, then passes with the fix. An initial
fixture matched continuation fusion; that successful run is not child-queue
proof. Requeue-only also failed at pending frame advancement. Those failures and
the review that identified the gap remain retained.

[Design](../design/vj-canonical-runtime-literals-2026-10-14.md) and
[correctness evidence](evidence/canonical-literals-20261014T084117Z/) (unavailable) document
the invariants and boundaries. Final ReleaseFast/ReleaseSafe product gates,
ReleaseSafe scheduler/GC, compiler-owned modules, product-owner checks, middleware
and complete Blog GA pass. Review found no remaining scoped issues after fixes;
static analyzers are unavailable. Failure-injection budgets exercise interrupted
literal publication and successful recovery. Full replacement correctness is
not established by these scoped gates.

The diagnostic profile confirms one scheduler child and zero fused entries.
It also reports zero native runs for the literal-bearing promoted fixture:
the shared direct-call eligibility proof conservatively rejects managed
references/allocation even for a rooted scheduler frame. This proves fallback
and GC recovery, not native helper execution. Native literal acceptance remains
open; separate rooted-frame and borrowed-call capability proofs before widening
admission or caching those results. No completion percentage is assigned.

[Current startup acquisition](evidence/canonical-literals-startup-20261014T091509Z/) (unavailable)
contains five application source-cold and five explicit GA checked-artifact
runs, separate database fixtures, response/header/body/root validation, and
SIGTERM exit zero. Source artifact/cache lookup is disabled; installed standard
library package artifacts remain available and OS caches are not flushed. This
is application-source attribution, not complete clean-machine startup evidence.
Artifact invocation is `vj run vjblog/.vjbuild/api`; adjacent discovery is not
measured. The acquisition CLI SHA-256 is
`fe9dd2a9aae4dea0f1fe2f9ddafbad6b1e3ea23ed64aa43c730b47d591181cda`.
Every gate/acquisition keeps its own binary hash, since builds can yield distinct
byte identities. The startup source/artifact/runtime hashes, source diff, exact
commands/environment, raw traces and executable acquisition script are retained.

| Phase/lane | Median, ms | Range, ms | Sample SD, ms | Evidence limit |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 17.262 | 16.537–18.419 | 0.778 | No observed improvement over preceding cohort |
| Source checked lowering | 8.118 | 7.834–8.523 | 0.322 | Attribution only |
| Source internal listener | 46.169 | 43.294–49.140 | 2.352 | Not complete application-ready acceptance |
| Artifact internal listener | 11.004 | 10.588–11.229 | 0.272 | Historical preceding cohort median 14.028; sequential generations |
| Artifact operation owner | 0.001 | 0.001–0.001 | 0.000 | Rounded trace precision; no zero-variation claim below resolution |
| Artifact load | 6.945 | 6.829–7.175 | 0.136 | Still retained startup cost |
| Artifact file read/digest | 3.264 | 3.083–3.382 | 0.115 | Digest subphase median 2.366, I/O median 0.867 |

The operation construction representation is removed and its recorded phase
cost fell from historical 3.687 ms to trace precision. First-use work is now
charged at execution; the startup oracle includes a validated health response.
Sustained throughput/latency/CPU/memory effects are unmeasured. Source listener
startup shows no corresponding improvement. No Node comparison was run.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Blog 1.0.0, exact application source/manifest/CLI hashes in current identity | Source listener 46.169 ms; independent acceptance metrics and Node ratios unknown | Five validated source rounds; limited causal confidence | Dependency admission 17.262 ms and lowering 8.118 ms remain | Retain completed semantic publication changes; profile remaining owners | Canonical runtime literals implemented | Source startup improvement unproven | Scoped correctness pass; startup parity unknown | Full source-cold definition, complete ready/first-response evidence, sustained metrics |
| Same Blog package, fresh GA artifact identity | Artifact listener 11.004 ms, owner 0.001 ms at trace precision, load 6.945 ms; Node ratios unknown | Five validated artifact rounds, retained failures and identities | Eager per-function constant ownership scanned/copied/allocated at construction | One lazy rooted program-literal owner and truthful allocation demand | Implemented/reviewed; typed-slot fallback verified | Constructor scan removed; sustained effects unknown | Scoped artifact/product gates pass | Rooted native admission, all-tier literal execution, independent full performance gates |
| Product root/async child regression, exact current runtime source hashes | Validated completion and stale unrooted garbage; performance/Node ratios unknown | Fast/Safe active tests; one non-fused scheduler child diagnostic | Premature GC retry consumption and discarded child Effect delivery | Quiescent retry ownership and Ready delivery of existing pending frame boundary | Implemented/reviewed | Correctness repair; performance unquantified | Root/child capacity recovery passes | Native helper remains unreachable under conservative admission; full lifecycle gate still open |

The original goal stays active. The next confirmed runtime boundary is the
shared eligibility proof for borrowed direct calls and rooted scheduler frames;
its conservative rejection currently prevents literal-bearing functions from
using the bounded native helper. Do not relax shared admission as a local
workaround. Architecture separation and explicit root/lifetime/fallback proofs
precede implementation and sustained measurements.

## Rooted native admission checkpoint

Rooted scheduler frames no longer depend on the borrowed direct-call whole-body
proof. They retain checked slots, owners and a durable cursor and resume the one
typed loop on native Handoff. The narrow borrowed proof/cache remains at borrowed
call boundaries. Removed the cold finalizer and duplicate native Effect/call
handoff dispatch; reference-bearing nonallocating batches use checked frame
publication. [Design and primary comparisons](../design/vj-rooted-native-admission-2026-10-14.md)
were recorded before implementation.

Review exposed a quantum-one livelock: declined host/indirect/closure/global
helpers consumed their only instruction budget without committing. Four emitter
paths now refund that debit before typed fallback. A bounded declining-host
regression reproduces failure before the fix and reaches the correct Effect
after it. Direct calls retain their separate budget contract. Native image
emitter version two prevents old images from carrying the incompatible budget
behavior into this generation. A real current image loads; changing only its
version to one rejects it and confirms checked-owner fallback. Earlier fixtures
that used an unavailable async task or completed host inline are retained but
are not budget-failure proof.

[Scoped evidence](evidence/rooted-native-admission-20261014T092120Z/) (unavailable) contains
passing final Fast/Safe product, Safe scheduler/GC, compiler/product-owner,
middleware and complete Blog GA checks. Native diagnostics prove actual native
execution: the literal fixture has 34 native runs and one opcode-15 capacity
handoff; the converted counter has 24 runs and twelve opcode-33 handoffs, with
each global increment validated. The one-step declined host reaches its pending
Effect. C++ review has no remaining findings; static analyzers are unavailable.
These are scoped gates, not complete replacement correctness.

[New startup acquisition](evidence/rooted-native-startup-20261014T095233Z/) (unavailable) has
five separately validated application source-cold and five explicit checked
artifact runs. The application source/manifest remain the recorded Blog 1.0.0
inputs; exact binary, artifact, runtime source, command and environment identities
are archived. Current acquisition CLI hash:
`42148a9427268738332c9820153ecaaa7f478e9eca3c126e86b0215829d7b777`.
Each health response validates body/header/schema/root state and shutdown exits
zero. Application artifact/cache lookup is disabled for source; installed std
packages and OS caches remain available. Internal listener trace is not full
CLI/application readiness, and environment bootstrap precedes trace construction;
the retained wall acquisition includes that bootstrap.

| Phase/lane | Median, ms | Range, ms | Sample SD, ms | Evidence limit |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 16.762 | 16.337–20.163 | 1.618 | Sequential attribution only |
| Source checked lowering | 8.186 | 8.073–8.583 | 0.199 | No established causal improvement |
| Source internal listener | 44.769 | 43.677–55.481 | 4.844 | Variation retained; full startup acceptance unknown |
| Artifact internal listener | 10.454 | 10.204–10.814 | 0.241 | Independent lane; preceding median 11.004 is historical |
| Artifact load | 6.671 | 6.599–6.890 | 0.133 | Retained startup cost |
| Artifact file read/digest | 3.159 | 3.118–3.335 | 0.104 | Digest subphase median 2.270 ms |
| Operation owner, both lanes | 0.002 | 0.002–0.002 | 0.000 | Trace precision; not sub-resolution zero variation |

No Node performance comparisons were run. Application-ready/first-response
acceptance, throughput, p95, CPU per validated response, memory, promoted and
steady-state acceptance and all Node ratios remain unknown.

## Shared environment configuration checkpoint

The user's annotation identifies env as independent convenience work and keeps
the main runtime goal unchanged. The [shared contract](../shared-environment-files.md)
and [design](../design/vj-shared-env-file-2026-10-14.md) are implemented: ordinary
VJ run reads the entry package `.env`, explicit files and no-env are supported,
Node Blog build/migrate/start load defaults before reading settings, and Python
has a reusable loader plus an exec launcher for any host executable. C++ hosts
can call the common header before threads. Existing getenv APIs remain unchanged.
The local template is packaged; real files remain ignored.

[Environment evidence](evidence/shared-env-20261014T093401Z/) (unavailable) validates one
non-secret fixture across C++/Python/Node and VJ source/artifact runs, empty and
nonempty process overrides, malformed/missing/empty explicit files, atomic
parsing, BOM/CRLF, no-env, child status and POSIX signals. C++/Python review is
clear after fixing export/CR/empty-path boundaries. An alleged newline mismatch
was withdrawn after exact-byte reproduction; retain the correction. Initial
test failures used a nonexistent io.println or assumed no CLI banner; the final
fixture uses io.print and checks only the application marker region. Windows
behavior remains unverified. Functional Node parser checks are not Node
performance comparisons.

## Ordinary Blog native execution and next call boundary

[The ordinary source diagnostic](evidence/rooted-native-blog-profile-20261014T095432Z/) (unavailable)
uses one explicit non-secret environment file and the standard product path.
After readiness it validates thirty-two health and thirty-two public-post
requests: status, complete JSON against SQLite-selected public rows, request IDs,
Content-Type/Length, cache and security headers. The logical database digest is
unchanged; SIGTERM exits zero. It records 65 validated responses, 13,879 native
runs and 8,752 handoffs. These instrumented counts are correctness/attribution
evidence only; performance scores are explicitly excluded.

Of those handoffs, 5,206 are direct calls, 2,630 host calls and 916 array
primitives. Direct dispatch records 3,242 Managed, zero NativeSynchronous and
160 asynchronous cases; another 1,964 direct rejects name target-plan reason two.
Source attribution identifies a confirmed representation defect:
`CheckedComponentProgram` publishes `native_activation_candidate` only when
`image_restore` is true. Source publications permanently classify synchronous
call sites as Managed even after promotion materializes the callee. That is
separate from the rooted-frame proof fixed here. Investigate generation-owned
call transfer/capability publication before implementation; do not remove
borrowed-call safety checks or preserve source/artifact-specific contracts.
The target-plan admission rejects require their own attribution.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Blog 1.0.0, current source/manifest/CLI identities | Source listener 44.769 ms; full independent metrics and Node ratios unknown | Five validated rounds; substantial observed variation | Root frame admission used borrowed whole-body capability, blocking literal native execution | Checked rooted cursor with per-operation native commit/fallback | Implemented/reviewed | Native capability now exercised; sustained improvement unquantified | Scoped root/GC/host/shutdown gates pass | Full replacement and independent performance gates |
| Same Blog package, fresh artifact identity | Artifact listener 10.454 ms, load 6.671 ms; Node ratios unknown | Five independent validated artifact rounds | Duplicated handoff dispatch could misclassify scalar fallback; declined helper debit caused quantum-one livelock | Resume same typed cursor and refund uncommitted debit; emitter version two | Implemented/reviewed | Correctness and reduced admission work; causal startup effect unproven | Current artifact/scoped product gates pass | All-tier/promotion/AOT/invalidation acceptance and sustained metrics |
| Ordinary Blog source, fixed copied SQLite fixture, one recorded env file | 65 validated responses, 13,879 native runs, 8,752 handoffs; all performance/Node metrics unknown | Exact headers/bodies/SQL/read-only digest and exit-zero oracle; diagnostic instrumentation | Source call sites gate native candidate on image hydration; 5,206 direct handoffs, zero native synchronous dispatch | Investigate immutable generation-owned native call facts distinct from semantic call identity | Confirmed source boundary, redesign pending | Unquantified | Native rooted execution demonstrated; borrowed call parity incomplete | Implement/verify unified source/artifact call publication and attribute reason-two rejects |
| Portable env fixture, exact loader/CLI hashes | Matching functional strings/overrides/status/signals; performance and Node ratios unknown | Current C++/Python reviews and cross-host fixture pass | Repeated environment assignments; incompatible optional-prefix/line/empty-path edge cases | Common literal subset/default precedence, startup loading, no shell evaluation | Implemented; ancillary request complete | Fewer passed variables; runtime performance effect unmeasured | macOS functional gates pass | Windows behavior unverified; main runtime goal unchanged |

The full original goal remains active. Continue at the confirmed source-only
call classification owner, with architecture/lifetime/concurrency/fallback
invariants and mature implementation comparison before code changes.


## Native call resolution and owned activation checkpoint

The env request is complete and remains ancillary. This checkpoint continues
native execution with the existing checked frame/cursor, not another whole-body
root eligibility cache. The [call-boundary design](../design/vj-native-call-resolution-2026-10-14.md)
records package identity, publication, lifetime, exception, fallback and scheduler
invariants before implementation. It applies the stable-identity/lazy-entry
separation described in the official .NET MethodDesc reference.

[Resolution and gate evidence](evidence/native-call-resolution-20261014T102029Z/) (unavailable)
retains a resolution-only diagnostic: all six converted-counter calls still
fail Managed entry reason ten. Inspection proves that direct entry incorrectly
passes its target as the optional indirect target, selecting an IndirectCall-only
branch. The corrected direct branch authenticates the same site/resolved owner,
pushes the same job's owned child, and returns Continue to the scheduler. No
borrowed proof or authority check is widened. Final Fast/Safe counter diagnostics
prove six activations, zero direct fallbacks and twelve scalar handoffs without
repeating the global update. Product tests, owner/compiler gates, middleware,
complete Blog GA and read-only C++ review pass. Static analyzers are unavailable.

[The current ordinary Blog diagnostic](evidence/native-call-resolution-blog-20261014T102456Z/) (unavailable)
uses binary a5ddeae87c7d703f42aadc426b18fc171dea12c677cb8a671736133ca6d2d344,
the same entry/manifest and copied logical SQLite fixture as the prior cohort.
It validates 65 complete responses/headers, unchanged logical database and exit
zero. Native runs remain 13,879; direct fallbacks are 46 (historical 5,206), owned
managed activations are 5,160, and reason-two rejects are zero. Total handoffs are
3,592 (historical 8,752). Both fixes were acquired together: do not attribute an
exact share to either fix. NativeSynchronous dispatch is still zero and managed
frames may independently execute native code. No borrowed completion is claimed.
Overlapping diagnostic CPU times do not prove reduced CPU per response.

[Fresh startup acquisition](evidence/native-call-resolution-startup-20261014T102510Z/) (unavailable)
retains five rounds for each lane; old startup values are historical.

| Current internal phase | Median ms | Range ms | Sample SD ms | Evidence limit |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 17.405 | 16.825–18.138 | 0.539 | OS caches retained, app artifact/cache disabled |
| Source checked lowering | 8.664 | 8.227–9.487 | 0.470 | Internal diagnostic phase |
| Source listener | 46.977 | 45.045–47.985 | 1.234 | Full application-ready acceptance unknown |
| Artifact listener | 11.336 | 10.656–11.863 | 0.530 | Independent fresh artifact identity |

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Bottleneck and root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Ordinary Blog 1.0.0, current binary and recorded source/fixture/env identities | 65 validated responses; direct fallbacks 46; all independent performance/Node metrics unknown | Exact body/header/SQL digest/shutdown oracle; instrumented counts | Logical symbol used as component index before site publication; direct owned activation entered indirect-only authentication | Publish reached semantic site, resolve package slot, use authenticated direct owned-frame entry | Implemented/reviewed | Removes 5,160 observed redundant direct fallbacks; sustained effect unquantified | Scoped Fast/Safe and Blog GA pass | Source/artifact native promotion metadata still differ; borrowed ABI and full tier acceptance |
| Same current package, source-cold and fresh artifact lanes | Internal listener 46.977/11.336 ms; all Node ratios unknown | Five validated rounds per lane; full variation retained | Call-boundary corrections do not resolve startup dependency/lowering cost | Retain separate lanes and current identities | Acquired | No causal startup improvement claimed | Scoped source/artifact health/shutdown pass | Full ready/first-response, throughput, p95, CPU, memory and optional AOT evidence |

The goal remains active. Next design work separates immutable semantic DirectSite
identity from generation-owned lazy native transfer/capability metadata. Source
sites still permanently publish Managed while image hydration can publish native
candidates. Do not solve that by eager callee preparation or a mutable semantic
site. Host handoffs (2,630) and array handoffs (916) also remain in the current
ordinary diagnostic and need their owning-boundary attribution. No Node
performance comparisons have been run.


## Unified generation-owned native call plans checkpoint

The [implemented design](../design/vj-generation-native-call-plans-2026-10-14.md)
separates immutable synchronous/asynchronous semantic call identity from lazy
native parameter-transfer metadata. One checked generation owns each atomically
published plan; source and artifact use the same builder. No whole-body root
eligibility cache, callee-startup scan or mutable native semantic classification
was added. Strict borrowed proofs stay runtime-owned and reject async edges.
The obsolete native capability field, image-only native classification, direct
site/target restorers and image-catalog flag were retired. EXI2 rejects EXI1;
producer identities and fresh artifacts retain the invalidation boundary.

[Implementation/gate evidence](evidence/native-call-plans-20261014T102919Z/) (unavailable)
retains all failures and corrections. An artifact round-trip exposed a genuine
one-formal/multiple-destination mismatch: the old target restorer checked slot
count as argument count. The shared target constructor now verifies exact shapes,
distinct destinations and complete formal coverage for both inputs. The original
dual-destination fixture passes unchanged. Other early fixture failures omitted
a FUNCTION_ID immediate or assumed one move instead of separate parameter/local
moves; these were fixture defects, not runtime regressions. The initial metadata
constness compile error and a wrong scheduler step spelling are also retained.

Current Fast/Safe active product tests prove cold callee laziness, concurrent
same-plan publication, three allocation-failure positions without partial state,
successful retry, source/artifact transfers/results and re-signed EXI1 rejection.
The pure-call fixture records nine actual borrowed scalar completions. The global
commit/conversion fixture retains six owned activations and twelve scalar
continuations without replay. Scheduler/GC, owner/compiler, middleware and full
Blog GA pass. C++ review is clear; an alleged scalar-vector OOM gap was withdrawn
after verifying reserve. clang-tidy/cppcheck remain unavailable.

[The current ordinary Blog diagnostic](evidence/native-call-plans-blog-20261014T104812Z/) (unavailable)
uses binary 19cf0fc004a91f0b44bc09374a895a43f42a99cd1d1d23e2ba61518af070d0d3,
the recorded entry/manifest, stable copied SQLite logical fixture and one explicit
non-secret env file. It validates 65 responses/headers/bodies, unchanged database
and exit zero. It records 1,281 borrowed direct completions (previously zero),
3,036 owned managed activations, 9,889 native runs, and 3,721 total handoffs.
Root native runs need not increase when borrowed calls remove child root entries.
Nested linear completion counts overlap top-level direct counts and must not be
summed. Per-target completion maps are incomplete for external logical targets
that exceed the component-indexed counter array; aggregate completion counts are
valid. No performance score uses these instrumented overlapping CPU phases.

[Fresh independent startup evidence](evidence/native-call-plans-startup-20261014T104920Z/) (unavailable)
retains five rounds per lane. Older startup/cohort numbers are historical; no
causal startup improvement is claimed from sequential acquisitions.

| Current internal phase | Median ms | Range ms | Sample SD ms | Limit |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 16.803 | 16.459–17.064 | 0.255 | App artifact/cache disabled; OS caches retained |
| Source checked lowering | 8.022 | 7.809–8.118 | 0.124 | Internal diagnostic phase |
| Source listener | 43.825 | 42.993–45.672 | 1.190 | Full ready/first-response acceptance unknown |
| Artifact listener | 10.303 | 10.171–10.740 | 0.216 | Separate fresh artifact identity |

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Bottleneck/root cause | Decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Ordinary Blog 1.0.0, current binary/source/fixture/env identities | 65 validated responses; 1,281 native direct completions; all independent performance/Node metrics unknown | Body/header/SQL digest/shutdown oracle and aggregate native counters; target-map limitation retained | Native transfer/classification was image-only and could not promote source sites | Immutable generation-owned lazy native plans; common semantic site/target constructors | Implemented/reviewed | Removes some owned child entries; sustained effect unquantified | Scoped Fast/Safe, GC/scheduler and Blog GA pass | Full tier/language/independent performance acceptance |
| Current source-cold and fresh checked artifact lanes | Internal listener 43.825/10.303 ms; Node ratios unknown | Five rounds per lane with complete variation and health/shutdown evidence | Startup dependency/lowering remains larger than artifact restore | Same package/runtime model and separate acquisitions | Verified scoped startup | No causal claim | Current source/artifact gates pass | Full ready/first response, throughput, p95, CPU, memory, optional AOT evidence |
| Current promoted Blog calls | Direct handoffs 175, including 129 borrowed host declines and 46 owned misses; root host 2,630 and array 916 | Diagnostic opcode/reason records; per-target external counter gap | Borrowed proof uses inline-host presence while borrowed helpers execute only nonallocating kernels | Reconcile proof with exact helper capability; canonicalize diagnostic target identity | Confirmed next boundary; implementation pending | Unquantified | No acceptance claim | Host effects/allocation attribution and current equivalent evidence |

The full goal remains active. Next resolve the confirmed borrowed host-proof
capability mismatch, then profile the remaining root host/array boundaries.
Preserve rooted-frame per-instruction continuation and strict borrowed authority.
Full ready/first response, throughput, p95, CPU per validated response, memory,
optional AOT and all Node ratios remain unknown; no Node performance comparisons
were run.


## Borrowed host capability and diagnostic identity checkpoint

[The implemented design](../design/vj-borrowed-host-contract-2026-10-14.md)
reconciles the transitive borrowed proof with the actual nonallocating,
reference-free kernel helper contract. General inline-host presence no longer
admits a borrowed body. Boundary hosts enter an owned checked child before a
borrowed prefix executes. Rooted per-instruction host behavior and its cursor
remain separate; no capability cache or independent runtime was added.

[Implementation and gate evidence](evidence/borrowed-host-contract-20261014T105702Z/) (unavailable)
retains Fast/Safe product, scheduler/GC, owner/compiler, middleware and complete
Blog GA passes. The deterministic Clock boundary produces exactly nine effects
and result 77 per call, nine owned activations, no direct fallbacks or borrowed
linear rejects, and one cached boundary-proof rejection. Pure native completion
and existing reference/allocation/continuation tests remain green. C++ review is
clear; static analyzers remain unavailable. Fixture failures used a nonexistent
Executed enum or failed to finish the isolated scheduler's explicit Return;
both corrections and failed acquisitions are retained.

Direct diagnostics now receive the authenticated component target from the
helper. The body logical symbol remains the verified native input; canonical
slots label completions, activations and cursor-matched handoffs. Unknown targets
are left unattributed rather than guessed. Diagnostic mutation stays on the
serialized runtime thread and grants no execution authority.

[The current ordinary Blog diagnostic](evidence/borrowed-host-blog-20261014T111148Z/) (unavailable)
uses binary 007dca528b35e5be6de15c9fadbdb30c8c8de460566df14a7ed93149fbf96b47,
recorded source/manifest/configuration and the stable logical SQLite fixture.
Sixty-five complete responses validate status, bodies, headers, unchanged
logical database and exit zero. Borrowed host declines are zero (historical
129), direct fallbacks 46 (historical 175), and direct native completions remain
1,281. Managed activations are 3,165. Target maps sum exactly to the completion
and managed-activation totals; older partial target maps are historical. Root
native runs are 9,889 and total handoffs 3,592. Instrumented counts/phases do not
establish CPU per response or throughput acceptance.

[Fresh startup evidence](evidence/borrowed-host-startup-20261014T111216Z/) (unavailable)
retains five source-cold and five explicit artifact rounds with current identities.

| Current internal phase | Median ms | Range ms | Sample SD ms | Limit |
| --- | ---: | --- | ---: | --- |
| Source dependency admission | 16.735 | 16.584–17.383 | 0.328 | App artifact/cache disabled; OS caches retained |
| Source checked lowering | 8.276 | 8.120–8.624 | 0.210 | Internal phase |
| Source listener | 44.126 | 43.661–46.497 | 1.269 | Full ready/first-response acceptance unknown |
| Artifact listener | 10.436 | 10.364–10.931 | 0.255 | Separate fresh artifact identity |

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Bottleneck/root cause | Decision | Implementation | Expected improvement | Acceptance | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current ordinary Blog 1.0.0 and exact binary/source/env/fixture identities | 1,281 native direct completions, 46 direct fallbacks; all independent performance/Node metrics unknown | Complete 65-response/SQL/shutdown oracle and canonical target sums | Borrow proof tested host presence while helper only supported leaf kernels; external ordinals escaped indexed counters | Shared descriptive leaf predicate and authenticated resolved diagnostic slots | Implemented/reviewed | Eliminates 129 observed borrowed declines; sustained effect unquantified | Scoped Fast/Safe and Blog GA pass | Full tier/language/independent performance acceptance |
| Current source/artifact cohorts | Internal listener 44.126/10.436 ms; Node ratios unknown | Five rounds each, variation retained | Startup dependency/lowering costs remain | Separate validated acquisitions with current identities | Verified scoped startup | No causal startup claim | Health/shutdown gates pass | Full ready/first response, throughput, p95, CPU, memory, optional AOT |
| Current rooted host helpers, same diagnostic | Variant Construct 477 and Copy 1,234 handoffs; all performance ratios unknown | Opcode/module/ordinal attribution plus current source contract | Root host rejects reference-bearing results, though nonallocating VariantCopy and rooted synchronous kernels share checked slots/root ownership | Reconcile rooted host kernel authority with the durable cursor and reference publication, retaining strict borrowed proof | Confirmed next owner boundary; implementation pending | Unquantified | No new acceptance claim | Root reference publication/GC stress and current equivalent evidence |

The full goal remains active. The highest-impact confirmed remaining root host
boundary is nonallocating reference-bearing VariantCopy (module 12, ordinal 4).
Implement only after defining owned-frame reference/lifetime/GC acceptance; do
not apply rooted permissions to borrowed callees. Variant construction (477)
and array primitive handoffs (916) need their own allocation attribution.
All full independent acceptance metrics and Node ratios remain unknown; no
Node performance comparisons were run.


## Rooted host reference publication checkpoint

The previous borrowed-host binary/cohorts are historical after this implementation.
The authoritative allocation plan classifies both inline VariantConstruct and
VariantCopy as nonallocating; the earlier suggestion that construction still
needed allocation attribution is superseded. The root host helper now uses the
existing rooted synchronous entry and checked reference publication. Borrowed
callee proof remains strict. No new eligibility cache, executor or ABI exists.

Fast/Safe product, Safe scheduler/GC, guarded ReleaseFast build, product/compiler
owners, middleware and Blog GA pass. The dynamic-string regression verifies dead
original source, copied active payload survival, unrelated garbage reclamation,
projection and retained results after close/collection. Review has no findings.
Gate evidence: `evidence/rooted-host-references-20261014T112050Z/`.

The current binary SHA-256 is
`49093d4717eeac5ec720903a07e4720e904ce6db616d9df68b4aaf026946fe78`.
The stable fixture logical database digest remains
`e3a2ee70d69c9e2a0063148d05dc7dcc562fba2bfcf67b85b76a84198a2cfa53`.
Sixty-five complete responses and exit zero pass. Variant host decline identities
are empty. CALL_HOST handoffs are 919 (historical 2,630), total handoffs 1,902
(historical 3,592), array-opcode handoffs 937 (historical 916). Native runs remain
9,889; direct completions 1,281 and direct fallbacks 46; managed activations 3,677.
Counter changes also reflect instruction progress and scheduling/promotion;
no CPU or throughput saving is inferred from them.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Ordinary Blog 1.0.0, current binary/source/manifest/env and stable SQLite identity | 65 validated responses; 1,902 handoffs; full performance/Node ratios unknown | `evidence/rooted-host-reference-blog-20261014T114444Z/`; complete response/database/shutdown oracle | Root host rejected reference results already supported by its rooted nonallocating kernel | Reuse rooted synchronous publication; retain borrowed proof | Implemented, reviewed | Removes observed variant declines; sustained improvement unquantified | Scoped correctness gates pass | Full replacement/tier and independent performance acceptance |
| Source-cold, five current rounds | Listener median 44.376 ms, range 43.927–46.027, SD 0.852; dependency 16.778 ms, lowering 8.072 ms; ratios unknown | `evidence/rooted-host-reference-startup-20261014T114445Z/`; commands/identities/raw rounds retained | Dependency/lowering cost remains | Separate source path, app cache/artifact disabled, OS caches retained | Reacquired | No causal startup improvement claim | Health/shutdown pass | Full ready and first valid response acceptance |
| Fresh checked artifact, five current rounds | Listener median 10.425 ms, range 10.363–10.947, SD 0.302; ratios unknown | Same startup cohort; fresh artifact identity | Remaining startup cost unassigned | Independent artifact lane | Reacquired | Unquantified | Health/shutdown pass | Full ready/first response, throughput, p95, CPU, memory, optional AOT |
| Same promoted Blog execution | 937 allocating array-opcode handoffs; 919 host handoffs; 46 direct fallbacks | Current profile; operation plan confirms arrays require allocation | Allocation boundary remains; detailed cost attribution pending | Profile allocating owners before redesigning publication/collection | Investigation next | Unknown | No new performance claim | Attribute time/allocation/lifetime cost and define acceptance |

The full goal remains active. No Node performance comparisons were run.


## Allocating-kernel attribution checkpoint

A missing profile scope at pending Effect completion made earlier array phase
counts zero despite 937 promoted array handoffs. The current implementation
adds one optional existing Scope after operation admission. It covers access,
capacity inspection, execution/publication, failures and retry attempts; GC
runs outside it. Counts must not be interpreted as successful allocations.
Disabled diagnostics read no clock. Product Fast, Safe GC and guarded product
build pass; C++ review has no findings.

Current binary: `94bf84a356f07abd371e419b8a06ff868a21b841c889e155a214ecdc18204ad6`. Five ordinary source runs each validate
65 complete responses, logical SQLite consistency and shutdown exit zero.
The complete package/source/env/database identities and raw profiles are linked
from `evidence/allocating-kernel-attribution-20261014T114734Z/rounds.json`.
All rounds have 637 ArrayBuild, 889 ArrayUpdate/Append, 1,876 Literal and 123
String completion attempts, 9,889 native runs and 1,902 native handoffs.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current ordinary Blog 1.0.0, five independently validated 65-response acquisitions | ArrayBuild CPU median 0.195705 ms, range 0.193057–0.213643, SD 0.008352; ArrayUpdate/Append 0.374037 ms, range 0.367493–0.399487, SD 0.013192; all Node ratios unknown | `evidence/allocating-kernel-attribution-20261014T114734Z/`; attempt counts identical, complete oracle; instrumented CPU only | Missing allocation completion scopes prevented cost attribution | Instrument existing owning boundary before runtime redesign | Implemented/reviewed/verified | Accurate attribution; no runtime speed claim | Product/GC and five ordinary acquisitions pass | Isolated copying cost and allocation handoff overhead |
| Same current profile | Native inclusive CPU median 8.634354 ms; boundary 22.653703 ms; not additive | Raw sampled scopes, period one; overhead retained | Native activation/boundary work larger than measured kernel execution; specific cause pending | Investigate rooted allocation handoff and resume before prioritizing buffer copying | Source contract inspected; redesign pending | Unknown | No performance acceptance | GC/cursor/retry proof and causal experiment |
| Current binary startup and independent performance | Ready/first response, source/artifact startup, throughput, p95, CPU per response, memory, AOT and ratios unknown | New producer invalidates earlier cohort as current evidence | No new startup/full workload acquisition | Preserve separate evidence identities | Pending | Unknown | Unknown | Full replacement gate and complete measurements |

All timings above cover instrumented startup plus requests; overlapping inclusive
scopes must not be summed or divided into validated-response CPU. Function CPU
is unavailable in sampling mode. The analysis attempt to sort unavailable values
failed and was recorded; no function ranking was fabricated. Array temporary
storage is copied again during defensive heap publication, but its isolated
impact is unknown. Rooted array allocations still always leave native whereas
Literal uses the existing capacity-bounded helper. This is the next boundary to
compare against quiescent GC and fallback invariants. The full goal remains active.


## Rooted bounded-allocation checkpoint

The rooted synchronous helper now accepts all checked allocating operation plans
through the existing capacity-bounded executor, extending its Literal-only
permission. Root host plans share this entry; Boundary host effects and borrowed
callee proofs retain their contracts. No GC occurs with borrowed native operand
views; insufficient demand returns before allocation/publication and resumes the
same cursor with refunded debit. Existing scheduler collection/retry/settlement
owns pressure. Allocation phase mapping is shared by pending/native scopes.

[Design](../design/vj-rooted-bounded-allocation-2026-10-14.md) records lifetimes,
concurrency, failure/cancellation and acceptance before implementation. LLVM's
nonrelocating safepoint reference-location principle supports retaining checked
roots at the quiescent cursor; no LLVM frame or collecting helper is introduced.
Fast/Safe product, Safe scheduler/GC, guarded product build, owner/compiler,
middleware and Blog GA pass. C++ review reports no findings. Evidence:
`evidence/rooted-bounded-allocation-20261014T115324Z/`.

Current binary SHA-256: `a960843c2d2c24dc7f8d9ec45673d7e5ac78be79b84999e02bff557e1433944f`.
Five ordinary source runs each validate 65 complete responses, unchanged logical
SQLite digest and shutdown exit zero. Every round records 8,952 native runs,
47 handoffs (all direct-call opcode 12), 1,281 direct completions, 47 direct
fallbacks and 3,676 managed activations. Historical attribution binary values
were 9,889 runs and 1,902 handoffs. Array and String handoffs are zero. Remaining
call/promotion count shifts are reported, not inferred as causal speed changes.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current Blog 1.0.0, five exact binary/source/env/fixture acquisitions | 47 direct handoffs; zero array/String handoffs; full performance/Node ratios unknown | Round links and complete SQL/response/shutdown oracle in gate evidence | Root helper restricted bounded allocation to Literal while arrays/String had same durable owners | One existing checked bounded kernel contract; retain quiescent GC fallback | Implemented/reviewed | Removes observed array/String handoffs; sustained effect unquantified | Scoped correctness and five acquisitions pass | Five-tier/full language correctness and independent throughput/latency/CPU/memory |
| Current instrumented allocation attempts | Build 637; Update/Append 889; CPU medians 0.186460/0.366084 ms; Literal 5,169 and String 1,042 attempts; ratios unknown | All five counts identical; raw timing/SD retained | Native allocation coverage was missing; attempts include capacity declines/retries | Attribute both owning boundaries with one phase mapping | Verified | Coverage only | Instrumented attribution available | Timings overlap and include startup/profiling; no validated-response CPU acceptance |
| Source-cold, five current rounds | Internal listener median 44.518 ms, range 43.411–47.344, SD 1.506; dependency 16.812 and lowering 8.014 ms; ratios unknown | `evidence/rooted-bounded-startup-20261014T120650Z/`; commands/current identities | Startup dependency/lowering remains | Independent source lane, app cache/artifact off | Reacquired | No causal improvement claim | Health/shutdown pass | Full ready/first-response acceptance |
| Fresh artifact, five current rounds | Internal listener median 10.920 ms, range 10.427–11.141, SD 0.311; ratios unknown | Same startup cohort, current artifact identity | Further artifact cost unattributed | Separate artifact lane | Reacquired | Unknown | Health/shutdown pass | Full ready/first response, AOT and independent steady state |
| Checked array pressure and root-map owner | Dead predecessor array remains rooted; available entries zero despite map excluding it | `pressure.stderr.txt`, `root-retention-gap.json`, source owner audit; reproduced | prune_roots deliberately clears only scalar dead flags and retains all reference-bearing slots | Prove exact immutable body/layout/capture map and complete opcode/phi/call/closure/await/native coverage before enabling precise reclamation | Confirmed next owning-boundary work; no GC workaround added | Unknown | Precise reclamation **not achieved** | Sound root-map publication and reference-lifetime acceptance |

Fixture setup failures (aggregate-layout identity, parameterized entry and
product Return coalescing) are separately documented. The pressure failure is
an actual existing root-retention limitation, not a test setup failure. The
capacity fallback test uses unrelated garbage; it does not replace or satisfy
the original dead-predecessor reclamation requirement. Earlier copied String
survival evidence also does not prove that its dead source slot was cleared.
The current known gap is kept explicit and will guide the next GC owner change.

Instrumented native CPU now includes allocating kernels and additional diagnostic
scopes; Literal/String coverage changes invalidate an equal-coverage timing
comparison. Dispatch median 24.189664 ms overlaps historical variation. No
uninstrumented speed, CPU per response, throughput, p95, memory or Node result
is claimed. The full goal remains active; no Node comparisons were run.


## Complete-body root maps and dead-reference reclamation checkpoint

The confirmed predecessor-array retention defect is fixed at its root owner.
Root maps require and pin the complete immutable checked body; publication is
transactional under the existing function mutex, with retryable OOM. Active
cursor/body/layout identities are validated before any frame changes. One backward
dataflow handles all admitted bodies, including predecessor-specific simultaneous
phi transfer. Quiescent pruning now clears dead reference flags as well as scalar
flags. No collecting native helper, additional cache or heap-size workaround was
introduced. Independent cell/task/global owners keep their contracts.

[Design](../design/vj-precise-reference-roots-2026-10-14.md) records invariants,
lifetimes, failures and acceptance before implementation. LLVM nonrelocating
safepoints and Go tracing principles informed the implemented owner contract.
Fast/Safe product, scheduler and GC gates, owner/compiler-owner, middleware and
Blog GA pass. Root-map OOM retry, three-entry array pressure, real cyclic String
phi swaps across source/artifact and interpreter/promoted lanes, shared String
cells and Task capture pass. Read-only C++ review has no findings. The previously
unwired fixtures required complete lazy metadata admission and always-active test
setup; these failures and the actual retention reproduction are retained separately.

Current binary SHA-256: `4de602f22420f9712123f5d1e4d1b88bba198b4acc7a9a22043c5f2b8adfda3e`.
Current gate/identity/diff/round evidence:
`evidence/precise-reference-roots-20261014T121145Z/`.
Five ordinary source runs each validate 65 full responses and unchanged logical
SQLite contents, then exit zero. Each records 8,952 native runs and 47 handoffs;
no speed improvement is inferred from unchanged counts. Instrumented inclusive
CPU medians: dispatch 25.854407 ms (range 24.036634–26.105423; SD 0.844975),
native 10.376026 ms (9.406232–10.556231; SD 0.468572), boundary 23.597854 ms
(21.969767–23.858062; SD 0.772912). These scopes overlap and include startup and
profiling overhead; they cannot be summed or called CPU per validated response.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Complete checked array pressure, exact String payload and three-entry heap | Dead predecessor reclaimed; append retry succeeds in interpreter/promoted; ratios unknown | Current product tests, original red and final green logs retained; direct reproduction | Reference-bearing flags exempted from dead-root pruning; provisional maps could be cached | Pin complete body and validate cursor/layout; transactional map publication; clear all dead flags | Implemented/reviewed/verified | Removes reproduced retention; application memory impact unknown | Scoped GC/cursor acceptance passes | Independent captured-cell retention and full language/tier correctness |
| Current Blog 1.0.0, five 65-response source runs | 325 validated responses; 47 handoffs per round; all independent performance values/ratios unknown | Current round links and exact binary/package/env/SQL/headers/body identities | Remaining direct-call handoffs and boundary CPU; specific next cost cause unproven | Preserve ordinary source product path and inclusive attribution | Acquired | Unknown | Complete scoped request/shutdown oracle passes | Sustained uninstrumented throughput, p95, CPU and memory |
| Current Blog 1.0.0, one configured 2,048-request rate-limit window | 2,049 validated: 2,048 success plus one denial; four collection attempts; ratios unknown | `evidence/precise-reference-gc-policy-blog-20261014T125007958800Z/`; durable per-response records, unchanged logical SQL digest, exit zero | Previous collection phase had no owning scope; historical zero was missing coverage | Instrument existing collection owner; retain ordinary limiter and validate its terminal denial | Implemented and reacquired after all gates | Observable GC boundary; no isolated speed claim | Live service/GC-boundary/shutdown scope passes | One extended round, limited read workload; full lifecycle/backend effects |
| Source-cold, five current rounds; artifact/cache off | Internal listener median 44.537 ms, range 42.650–47.333, SD 1.933580; dependency median 16.537 ms, range 16.211–18.833, SD 1.068303; lowering 8.271 ms, range 7.911–8.735, SD 0.301105; ratios unknown | `evidence/precise-reference-startup-20261014T125007Z/`; current binary and source identities | Dependency admission and lowering remain material startup costs | Keep source and artifact lanes independent | Reacquired | Unknown | Health/schema/headers/shutdown checks pass | Full application-ready and first-response acceptance |
| Fresh checked artifact, five current rounds | Internal listener median 10.776 ms, range 10.426–11.713, SD 0.499379; ratios unknown | Same current startup evidence, exact rebuilt artifact hash | Remaining artifact startup cost not isolated | Separate explicit artifact product lane | Reacquired | Unknown | Scoped startup correctness passes | AOT, full startup acceptance and five coordinated mechanisms |

The extended workload uses the existing `VJBLOG_RATE_LIMIT_MAX_REQUESTS=2048`
configuration and validates enforcement. It is a separate workload identity;
its counts/times are not compared with 65-request rounds. The earlier long run
with the default limit correctly encountered HTTP 429 after 100 valid responses;
its failed acquisition remains evidence, not a GC failure. Earlier current-turn
acquisitions preceding the collection-scope change are now historical, with their
original binary identities retained. Collection counters count attempts including
admission failure; successful long-run responses and exit do not establish every
collector edge case. All full performance metrics and Node ratios remain unknown.
The goal remains active, and no new Node comparisons were run.


## Dependency admission attribution checkpoint

Previous checkpoint classification: progress (owning GC change, passing gates and
new current ordinary-workload evidence). Current source inspection and three fresh
ordinary source acquisitions locate dependency-admission work in semantic
validation; no compiler/runtime behavior was changed in this checkpoint.

Current binary remains `4de602f22420f9712123f5d1e4d1b88bba198b4acc7a9a22043c5f2b8adfda3e`.
The detailed cohort adds existing declaration/pass diagnostics and is a separate
measurement identity; its monotonic wall times include output and scheduling.
Three health/schema/header/shutdown checks pass. Source snapshots, exact command,
environment, identities and raw traces are archived in
`evidence/dependency-cost-attribution-20261014T125349Z/` and
`evidence/dependency-detail-startup-20261014T125350Z/`. The second round has a
large whole-startup outlier (internal listener 144.551 ms versus 51.428/51.166);
it is retained without attributing that variation to one subsystem.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current Blog 1.0.0, three ordinary source runs with detailed diagnostics | 19 dependency modules each round; Validation wall 12.572/27.224/13.274 ms; median 13.274, range 12.572–27.224, sample SD 8.264144; ratios unknown | Raw pass profiles and source snapshots; whole-cohort timing perturbed, stable module counts | Validation dominates dependency pass totals; isolated owning operation still unknown | Attribute semantic type-check/publication before redesign | Diagnostic acquisitions complete; no behavior change | Unknown | Full scoped health/shutdown checks pass | Exact reset/publication versus semantic checking cost |
| Same cohort, all application analyzers including entry | 13,368 expression visits, 3,469 statement visits, 306 initialization bodies, 469 checked declarations in every round; type-validation scope 11.277/23.324/11.782 ms; ratios unknown | Structured existing cost scopes; these totals include entry and must not be called dependency-only totals | Type-check/publication scope is largest validation component; AST visit count alone does not prove duplicated semantics | Preserve complete transitive checking, including uncalled bodies | Scope inspected | Unknown | Stable semantic visit counts | Finer cost isolation and owner-local publication invariants |
| Function call publication reset in current source | Per-function begin scans all existing module call facts and clears/rebuilds every remaining call key; isolated milliseconds unknown | CodeGraph call flow and exact current source, `type_checker.cpp` snapshot | Confirmed repeated cross-function registry work; contribution to measured wall time not established | Next isolate reset/reindex work; compare owner-local publication against module-wide replay | Owning source behavior confirmed, redesign not implemented | Unknown until causal evidence | No performance claim | Nested/inferred/failed function publication, immutable summary seal and consumer migration |

Do not sum nested inclusive scopes or compare this diagnostic cohort with the
lighter five-round startup cohort as a speed result. Full performance values,
Node ratios and replacement completion remain unknown. No Node comparisons ran.


## Isolated call-publication reset cost checkpoint

Previous checkpoint classification: progress (new equivalent product attribution,
source owner inspection and evidence changing the next safe action). This
checkpoint adds a local RAII diagnostic to the existing semantic detail switch
at function publication reset. It reports scan/reinsert counts and monotonic wall
time, including summary replacement and exceptional attempts; disabled diagnostics
read no clock or print. No extra registry, selector, root or semantic permission
was introduced. [Design](../design/vj-call-publication-attribution-2026-10-14.md)
records boundaries and acceptance before implementation. C++ review has no findings.

Current binary SHA-256:
`5f5a9e0a7441ee0a9848a3f2d75831b750333c4c672f22daf120f6ee294690a9`.
Guarded Fast product/build, owner/compiler-owner, middleware and Blog GA pass.
Current evidence: `evidence/call-publication-attribution-20261014T125816Z/`.
Five ordinary source runs validate 325 complete responses, unchanged logical
SQLite contents and exit zero; every round records 8,952 native runs and 47
handoffs. These normal runs have no reset diagnostic output. Current producer
invalidates previous binary cohorts as current performance evidence.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current Blog 1.0.0, three detailed source acquisitions, all application analyzers including entry | 262 function attempts and 13,535 scan/reinsert operations each round; reset wall median 0.430126 ms, range 0.427557–0.446374, sample SD 0.010204; ratios unknown | `evidence/call-reset-detail-startup-20261014T125929Z/`; complete source/function records and current identities | Cross-function replay is real but its measured scope is small; it cannot explain dominant validation wall cost | Deprioritize reset-only optimization and isolate body checking/publication | Attribution implemented/reviewed/verified; publication redesign not implemented | Unknown | Three full scoped health/shutdown checks pass | Finer type-check/publication scope and causal implementation |
| Current Blog source-cold, five separate rounds | Internal listener median 65.698 ms, range 57.205–74.947, SD 6.880985; dependency 21.737 ms, range 20.919–33.246, SD 5.230488; lowering 10.655 ms, range 9.657–12.092, SD 1.095923; ratios unknown | `evidence/call-reset-startup-20261014T125930Z/`; exact binary/source/env | Broad variation across startup components, cause unknown | Retain all rounds and avoid assigning slowdown to the new diagnostic | Reacquired with current producer | Unknown | Health/schema/headers/shutdown pass | Full ready/first response and uninstrumented acceptance |
| Current checked artifact, five separate rounds | Internal listener median 13.638 ms, range 12.280–15.187, SD 1.173176; ratios unknown | Same current startup cohort, fresh artifact identity | Remaining artifact startup cost unattributed | Preserve independent artifact lane | Reacquired | Unknown | Scoped startup correctness passes | Full startup, AOT and tier acceptance |
| Current ordinary Blog, five 65-response runs | 325 complete responses; all independent throughput/p95/CPU/memory and Node ratios unknown | Gate evidence round links and complete SQL/response/shutdown oracle | Remaining activation/boundary and compiler publication work | Continue highest-impact measured owning cost | Scoped oracle passes | Unknown | Correctness evidence only | Full replacement gate, five coordinated mechanisms and performance metrics |

Detailed diagnostic output perturbs total wall time; reset-scope measurements
exclude their own report writes but not prior observation/scheduling effects.
No startup speedup or regression is attributed to this change. This checkpoint
rejects the initial priority hypothesis that registry reset was the main source
of validation cost; it does not erase the repeated work or fabricate its broader
scaling impact. Root lifetime semantics are unchanged, and the previous collector
checks remain historical behavioral evidence. No Node comparisons ran. The full
goal remains active.


## Checked body publication cost checkpoint

Previous checkpoint classification: progress (isolated registry measurements
rejected a dominant-cost hypothesis and changed the next action). This checkpoint
attributes the existing publish_checked_body_fact owner with checker-local trivial
counters and RAII monotonic wall timing under the existing detail/module filter.
Reset clears counters; destroy reports before state clearing. Disabled observation
reads no clock and prints nothing. No semantic admission, root, cache or selector
changed. [Design](../design/vj-body-publication-attribution-2026-10-14.md) defines
failure/lifetime/count boundaries before implementation. C++ review has no findings.

Current binary SHA-256:
`b7f7be7d8cffc3e7f8f8c53cad711fa8ed1a4ef5108857aa4344305211a29f7d`.
Guarded Fast product/build, owner/compiler-owner, middleware and Blog GA pass.
Five ordinary source runs each validate 65 complete responses, unchanged logical
SQLite contents and shutdown exit zero. Normal runs contain no publication
attribution output. Source/artifact cohorts are newly acquired for this producer;
previous binary results are historical evidence.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current Blog 1.0.0, three detailed source runs; application analyzers including entry | Each has 21,176 attempts, 16,202 inserts, 4,974 refreshes; inclusive publication wall median 3.331810 ms, range 3.284943–3.380795, sample SD 0.047930; ratios unknown | `evidence/body-publication-attribution-20261014T130311Z/` and `evidence/body-publication-detail-startup-20261014T130457Z/`; exact source/function/config identities | Publication is a material portion of observed validation; avoidable portion not yet isolated | Put final expression publication at its owning completion boundary while retaining child facts and contextual conversion evidence | Attribution implemented; completion-boundary redesign pending invariants | Unknown until implemented/verified | Three health/header/schema/shutdown acquisitions pass | Expected-context delegation, nested lambda/call and failure/conversion tests |
| Current expected expression completion flow | Ordinary checker publishes, then expected wrapper adjusts conversions and republishes same expression in delegation branches; cost per redundant refresh unknown | Current source and snapshots `type_checker.cpp`; observed refresh count does not prove all are redundant | Provisional/intermediate completion publication is replayed across semantic wrapper boundaries | Compare exact-expression deferred publication with current replay; never suppress children or checking | Owning source flow confirmed | Unknown | No semantic change or speed claim | Correct final owner and complete structure/conversion publication |
| Current source-cold, five rounds | Internal listener median 46.689 ms, range 44.752–48.097, SD 1.357659; dependency 18.130 ms, range 17.541–18.644, SD 0.439882; lowering 8.178 ms, range 8.034–8.366, SD 0.141613; ratios unknown | `evidence/body-publication-startup-20261014T130457Z/`; current binary/source | Body-check/publication cost remains; broad prior startup variation has no causal attribution | Retain separate diagnostic and startup identities | Reacquired | Unknown | Scoped health/shutdown checks pass | Full ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 10.861 ms, range 10.360–10.977, SD 0.303639; ratios unknown | Same current startup cohort, exact fresh artifact | Remaining startup work not isolated | Preserve independent artifact lane | Reacquired | Unknown | Scoped startup correctness passes | AOT, five tiers and complete startup acceptance |
| Current ordinary source Blog, five 65-response runs | 325 complete responses; independent throughput/p95/CPU/memory and all Node ratios unknown | Current gate evidence round links and full SQL/header/body/shutdown oracle | Remaining runtime and compiler costs require owning evidence | Ordinary product path throughout | Scoped checks pass | Unknown | Correctness only | Complete replacement and independent metric acceptance |

The fine publication clocks perturb the validation cohort. Timings cover metadata
allocation/copy/update and temporary cleanup, including exceptional attempts;
counts are not successful package admissions. They exclude semantic recursion
before publication but are not isolated allocator CPU. Do not sum overlapping
inclusive scopes or label these totals dependency-only, CPU per response or
steady-state performance. No Node comparisons ran. The goal remains active.


## Final expected-expression completion checkpoint

Previous checkpoint classification: progress (implemented attribution and fresh
ordinary-workload evidence identified completion replay). The ordinary expression
checker now has one internal by-value completion owner. Expected-type delegation
runs the same semantic work but leaves the current expression's publication to
the wrapper after final conversion retention. Child checks, preorder registration,
callable inference, roots and errors retain their own contracts. No AST cache,
checker-wide suppression, eligibility selector or duplicate checker was added.
[Design](../design/vj-expression-completion-boundary-2026-10-14.md) records the
comparison with Rust's in-progress adjustment evidence, invariants and acceptance.

The new source/artifact gates found independent product gaps: FNC1 rejected
existing IntToFloat33 at an old EqualFloat32 bound, and CLI phase/strategy banners
made program stdout differ across owners. The codec now includes IntToFloat and
rejects its unknown successor; normal source/artifact/checked-package stdout is
program-owned. Requested command outputs and error reporting remain. Invalidation
checks now use positive digest and source-phase trace evidence instead of banners,
retaining two dependency mutations and immutable explicit artifacts. A fixture
syntax error and stale-producer preliminary acquisition are separately retained;
neither is presented as a runtime failure or passing performance result.

Current binary SHA-256:
`056cbc85d9549ca588f865ec56c11428f1d4f5c73a8471bb4766e63170b9228e`.
Fast/Safe product checks, owner, ten compiler-owner cases, middleware, corrected
invalidation and full Blog GA pass. Three conversion cases execute both source
and fresh artifact with exact stdout; invalid uncalled child admission requires
its missingValue diagnostic before user effects. C++ and Python reviews have no
remaining findings. Evidence: `evidence/expression-completion-20261014T130955Z/`.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current Blog 1.0.0, three detailed ordinary source runs | 17,154 attempts and 952 refreshes; inserts 16,202, expression visits 13,368, statement visits 3,469 unchanged in every round; ratios unknown | `evidence/expression-completion-detail-startup-20261014T132411Z/`; current binary/config/source identities | Expected wrapper replayed completed ordinary expression metadata before final conversion | Explicit per-call completion owner; final wrapper publication after adjustment | Implemented/reviewed/verified | Removes 4,022 measured publications; overall speed unknown | Stable semantic visits plus scoped source/artifact/request gates pass | Remaining 952 refreshes and dominant unisolated checking work |
| Same diagnostic cohort | Inclusive publication median 3.018080 ms, range 3.003972–3.135581, sample SD 0.072257; historical median 3.331810; Node ratios unknown | Raw per-analyzer diagnostic records, clocks perturb the cohort | Metadata copying/indexing remains material; isolated allocator and uninstrumented effects unknown | Preserve attribution without claiming overall speed | Acquired | Unknown outside this scope | Attribution only | Full startup/CPU/memory acceptance |
| Current conversion semantics and artifact identity | Numeric/grouped child, contextual captured lambda and array conversions execute identically in source/artifact; unknown next opcode rejected | Compiler-owner output and product certificate tests | Certificate opcode boundary omitted existing conversion; legacy stdout banners differed | Repair owning closed opcode coverage and one program stdout contract; traces prove artifact use | Implemented/reviewed/verified | Correct artifact/output behavior; no speed claim | Ten scoped cases and current Blog GA pass | Full language/artifact invalidation matrix and five coordinated tiers |
| Source-cold, five current rounds; artifact/cache disabled | Internal listener median 48.221 ms, range 47.709–50.340, SD 1.022617; dependency median 18.676 ms, range 18.152–19.524, SD 0.556467; lowering 8.843 ms, range 8.610–9.738, SD 0.445737; ratios unknown | `evidence/expression-completion-startup-20261014T132411Z/`; exact current commands/identities | Source admission/lowering remains; complete startup speed change unproven | Separate lane and retain variation | Reacquired after full corrected scoped gate | Unknown | Health/header/schema/shutdown pass | Full application-ready and first-valid-response acceptance |
| Fresh checked artifact, five current rounds | Internal listener median 11.934 ms, range 10.801–13.372, SD 0.984013; ratios unknown | Same current startup cohort, fresh artifact identity | Remaining artifact startup cost not isolated | Independent artifact lane | Reacquired | Unknown | Scoped startup correctness passes | AOT and independent performance acceptance |
| Current ordinary Blog source, five short acquisitions and one distinct 2,048-request limiter window | 325 short validated responses; long 2,049 = 2,048 successful plus one expected denial, four collection attempts, database unchanged, exit zero; all full performance metrics/ratios unknown | Round links and `evidence/precise-reference-gc-policy-blog-20261014T132413187451Z/`; complete oracle | Runtime/lifecycle scopes remain independent from compiler publication counts | Ordinary product paths and genuine configured limiter enforcement | Current acquisitions pass | Unknown | Request/GC-boundary/shutdown scope passes | Full replacement correctness and independent throughput/p95/CPU/memory/Node evidence |

Instrumented publication timing is inclusive monotonic wall, not CPU per response.
Do not sum overlapping scopes or interpret fewer publication calls as fewer semantic
checks, measured memory savings, throughput gains or full acceptance. The remaining
refreshes may represent legitimate contextual/variable completion. Earlier cohorts
are historical. Failed temporary artifact bytes are unavailable after test cleanup;
commands, diagnostics, exact fixture source and provenance are retained without
invented hashes. No Node comparisons ran. The full goal remains active.


## Promotion worker lifetime and published execution checkpoint

Previous checkpoint classification: progress. The next confirmed runtime boundary
was asynchronous promotion: admission shared a long compiler lock, and even an
already published native entry took the code-storage lock. Genuine paused compiler
callbacks reproduced both blocking failures before repair. Two other defects were
verified: quota rejection poisoned baseline admission, and implicit future member
destruction could outlive coordinator state. Atomic catalog snapshots, explicit
retirement/drain, retryable reservation admission and release/acquire publication
of the sole native entry repair their owning boundaries. AOT explicit preparation
now rechecks retirement under the publication lock. Rooted retirement fallback
continues at the same checked cursor without replay.

Design: [worker lifecycle](../design/vj-tier-worker-lifecycle-2026-10-14.md).
Current binary SHA-256:
`6fc74c326e532abb7af5218edab560c257fc63b8958ae953f89f1fcbe985ea73`.
Evidence: `evidence/tier-worker-lifecycle-20261014T133622Z/`, including failure
records, source snapshots, exact commands, review resolution and acquisition links.
Fast/Safe product, scheduler, GC, owner, compiler-owner, middleware and full Blog
GA pass. Earlier fixture field errors and the invalid intermediate continue are
retained separately from the actual behavioral red tests. No Node comparisons ran.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Checked five-function coordinator fixture; genuine paused compilation | Scheduling and published native execution return before compiler release; native result 42; ratios unknown | Behavioral red/green product tests; high scoped confidence | Long compiler/catalog locks reached admission and execution of published entries | Separate short registration lock; sole atomic entry published after allocation; readers pin catalog | Implemented/reviewed | Removes confirmed lock dependency; end-to-end speed unknown | Fast/Safe pass | Real promoted throughput/p95/CPU/memory |
| Same coordinator; two-job pressure, submission OOM, retirement and AOT preparation | Retry succeeds after capacity release; destructor drains; retired jobs cannot publish; ratios unknown | Deterministic controlled lifecycle tests | Attempt flag preceded reservation; future fields joined after dependent state; late explicit publication and non-atomic catalog reads | Reserve then mark, rollback submission, atomic snapshots, explicit drain and publication retirement check | Implemented/reviewed | Correct lifecycle; worst-case shutdown duration unknown | Scoped tests and scheduler/GC pass | Full cancellation/shutdown/concurrency matrix |
| Blog 1.0.0 ordinary source, five 65-response rounds | 325 validated responses; each 8,952 native runs and 47 handoffs; SQL unchanged, exit zero; all independent performance metrics and ratios unknown | Five linked acquisitions with full status/body/header/database oracle | Remaining runtime costs not isolated by this repair | Ordinary source and unified owner | Reacquired | Unknown | Scoped request/shutdown checks pass | Full replacement correctness and metric thresholds |
| Same package, distinct configured 2,048-request limiter window | 2,049 validated responses: 2,048 successes plus expected 429; four collection attempts, 368,020 native runs, 2,029 handoffs; SQL unchanged, exit zero; ratios unknown | `evidence/precise-reference-gc-policy-blog-20261014T140611270824Z/` | GC/cancellation coverage remains separate from compiler coordination | Preserve real workload and limiter behavior | Reacquired | Unknown | Scoped GC-boundary/request/shutdown pass | Collection success cost and full memory acceptance |
| Current source-cold, five rounds, cache/adjacent artifact disabled | Internal listener median 46.919 ms, range 46.585–51.960, sample SD 2.446234; dependency median 18.513 ms, range 18.018–19.177, SD 0.482068; lowering median 8.609 ms, range 8.421–9.049, SD 0.254044; ratios unknown | `evidence/tier-worker-startup-20261014T140612Z/`; exact identities and raw rounds | Source admission remains; overall causal change unproven | Independent diagnostic source lane | Reacquired | Unknown | Health/schema/headers/shutdown pass | Complete application-ready/first-valid-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 10.794 ms, range 10.774–11.536, sample SD 0.384926; ratios unknown | Same startup cohort and artifact hash | Remaining artifact work not isolated | Preserve separate artifact lane | Reacquired | Unknown | Scoped startup passes | AOT and independent startup thresholds |
| Five coordinated tier architecture | Distinct optimizing JIT acceptance unknown | Current compile_jit source audit | compile_jit still constructs a baseline-emitter catalog | Investigate actual promotion/code ownership before claiming five-tier completion | Gap confirmed; redesign pending | Unknown | Incomplete | Distinct optimization, trace execution and full AOT package evidence |

These internal listener timestamps are not end-to-end application-ready acceptance.
Controlled pauses are correctness reproductions, not microbenchmark performance.
Collection events count attempts, not successful collections or CPU savings. Five
rounds expose variation but do not establish causal improvement or complete
uncertainty bounds. Earlier binary cohorts are historical. The full goal remains
active; the next architectural investigation is actual optimizing promotion and
code ownership, independent of the completed environment-file work.


## Actual tier execution attribution checkpoint

Previous checkpoint classification: progress. The next source audit confirmed
that compile_jit still invokes the baseline emitter and trace specialization is
consulted only in the shared checked loop after native handoff. Existing
nativeRuns combined setup attempts; publication events could not prove tier use.
Added four fixed scheduler-thread counters to the existing optional profiler:
rooted baseline/JIT/optimized catalog entry attempts and successful specialized
trace instructions. No feedback, execution selector, code ABI, root, quantum or
artifact semantics changed. Additive fields preserve existing diagnostic formats.
[Design](../design/vj-tier-execution-attribution-2026-10-14.md) defines placement,
lifetime, failure and interpretation boundaries. This implements attribution,
not a distinct optimizer. V8's Maglev comparison informs the code-version boundary;
its published performance numbers are not VJ evidence.

Current binary SHA-256: `baa56c12c4542a2a92a0aaf99f04f5e99735737762cff2f1f568b4ea01aea858`.
Evidence: `evidence/tier-execution-attribution-20261014T141012Z/`.
Fast/Safe product, owner, compiler-owner, middleware and full Blog GA pass. C++
review has no findings. Five ordinary short acquisitions, one distinct GC-policy
acquisition and five rounds per startup lane pass. The trace summarizer's optional
metadata-field handling was corrected without rerunning the acquired workload.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Blog 1.0.0 ordinary source, five 65-response rounds | 325 validated responses; JIT rooted entry attempts 4055, 4054, 4056, 4055, 4060; 14 JIT and two trace publications per round; zero trace instructions; optimized entries zero; ratios unknown | Exact raw profile, startup trace, SQL/status/body/header/shutdown oracle in acquisition links | Publication did not establish actual trace use | Attribute acquired catalog entry and committed trace execution | Implemented/reviewed | Attribution only; speed unknown | Scoped requests/shutdown pass | Distinct optimization and real trace execution |
| Same package, distinct configured GC-policy window | 2,049 validated responses; 359,576 JIT entries, 8,444 baseline entries; 36 JIT/eight trace publications, zero trace instructions; ratios unknown | Linked long acquisition; current binary/source/manifest/database hashes | Trace specialized loop sits after native execution and is unused in this workload | Integrate specialization into promotion/code versions; do not tune thresholds to mask the gap | Root cause confirmed; optimizer redesign pending | Unknown | Correctness acquisition passes; five-tier requirement incomplete | Guards, materialization, liveness/root/quantum boundaries and actual specialization |
| Current compiler/code ownership | 36 functions have repeated baseline-emitter events, 73 total emits; byte hashes and isolated waste CPU unknown | duplicate-emission.json and current compile_jit source | Feedback publication builds another catalog using identical emitter and checked inputs | Replace duplicate baseline emission with genuine optimized code-version publication under one runtime contract | Architecture gap confirmed | Unknown | No distinct optimizer acceptance | One coordinated code owner and verified optimized lowering |
| Current source-cold, five rounds | Internal listener median 46.898000 ms, range 45.128000–48.160000, sample SD 1.146966; Node ratios unknown | Current independent startup cohort | Source admission remains; startup effect not causally isolated | Preserve source lane with cache/adjacent artifact disabled | Reacquired | Unknown | Health/schema/header/shutdown pass | Complete application-ready and first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 10.537000 ms, range 10.262000–11.713000, sample SD 0.597885; Node ratios unknown | Same cohort, fresh artifact identity | Artifact startup cost remains unisolated | Preserve artifact lane | Reacquired | Unknown | Scoped startup passes | AOT and independent thresholds |

Rooted entries count attempts through a pinned catalog, including rejected or
handoff runs; borrowed/helper execution lies outside this counter scope. Trace
counts exclude publication, failed operations, terminators and ordinary checked
instructions. Zero in these workloads does not prove that no other workload can
execute a trace. Inclusive sampled clocks perturb acquisitions and cannot be
summed as CPU per validated response. These are neither steady-state nor Node
comparisons. All full throughput, p95, CPU, memory and end-to-end startup metrics
remain unknown; earlier producer cohorts are historical. The goal stays active.


## Unified native code-version checkpoint

Previous checkpoint classification: progress. Actual ordinary-tier attribution
confirmed duplicated baseline emission and unused trace specialization. Replaced
compile_jit/jit_catalog with private optimizing versions in the single native
catalog and memory manager. A worker produces immutable code, retains a unique
catalog identity token plus checked program, and publishes under the existing
retirement mutex. Execution pins the latest atomic version without a compiler
lock. AOT recovery fills this same catalog instead of constructing another owner.

The first lowering reuses the prior scalar result across adjacent native scalar
operations. It preserves initialized-input checks and commits result slots/cursor
per instruction. Resume entries reload canonical state; helpers, batches, copies,
references and block boundaries invalidate reuse. A function without actual
removed loads declines promotion rather than publishing identical baseline bytes.
No separate checked generation, eligibility cache, adapter or runtime was added.
[Design](../design/vj-native-code-versions-2026-10-14.md) defines the comparison,
lifetimes, failure modes, root/cursor boundaries, migration and acceptance.

Current production binary SHA-256: `c25c78074bb535c2b2bf3039c72e915ef8d9fe980455db02cb3f4645316dd943`.
Evidence: `evidence/unified-native-versions-20261014T141911Z/`.
Final Fast/Safe product, scheduler/GC, owner, compiler-owner, middleware and full
Blog GA pass. Additional differential Fast/Safe tests pass after test-only
strengthening; production bytes remained identical, so current acquisitions were
not invalidated. Reviews have no remaining findings. Retained failures distinguish
missing type roots, the mixed-source intermediate compile and the direct fixture's
missing lazy-plan admission from runtime behavior. LLDB confirms that fixture's
null frame dereference. No failed check is represented as passing acceptance.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Checked scalar/global/lifecycle fixtures on current runtime | Same catalog for multiple JIT functions; nonzero removed loads; unprofitable function declines; baseline/optimizing result42; quantum-one resume; exact101..114 global sequence; ratios unknown | Always-active Fast/Safe checks, paused workers, retirement/OOM/GC and C++ reviews | JIT duplicated baseline owner/bytes; publication needed stable identity and exact state reconstruction | One catalog, private immutable versions, unique retained token, root-free register reuse with canonical commits | Implemented/reviewed/verified | Removes duplicate catalog and proven redundant scalar loads; total benefit unknown | Scoped gates pass | Full optimizer, trace/native integration and quantitative acceptance |
| Blog 1.0.0 ordinary source, five 65-response rounds | 325 validated responses; each 37 unique baseline emissions and one optimizing publication, repeated baseline functions zero; JIT routing 368, 370, 372, 372, 372; trace instructions zero; ratios unknown | Linked raw traces/profiles plus full response/database/shutdown oracle | Historical second catalog re-emitted baseline; many functions have no current scalar reuse opportunity | Publish only genuine optimizing code versions in existing owner | Reacquired | Ownership/duplicate-emission gap repaired; full speed unknown | Request correctness passes | Broader lowering and actual trace execution |
| Same package, distinct configured GC-policy window | 2,049 validated: 2,048 successes plus expected429; 37 unique baseline emissions, zero repeats, 11 compiled/published optimizing versions; 133,885 JIT-routed rooted entries; four collection attempts; SQL unchanged; exit zero; trace instructions zero; ratios unknown | Linked long acquisition with current source/binary/manifest/config/SQL identities | Trace still executes only after native handoff; current optimization coverage is limited | Next native specialization must share the version publication and cursor boundary | Code versions implemented; trace integration pending | Unknown | Scoped long request/GC-boundary/shutdown passes | Full trace, cancellation, AOT and independent performance matrix |
| Current source-cold, five rounds | Internal listener median 48.251000 ms, range 46.814000–49.967000, sample SD 1.185053; ratios unknown | Current independent startup acquisition | Source checking/lowering persists; causality unmeasured | Preserve cache/adjacent-disabled source lane | Reacquired | Unknown | Health/schema/header/shutdown passes | Full end-to-end ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 11.388000 ms, range 11.193000–11.552000, sample SD 0.168198; ratios unknown | Same cohort and fresh artifact identity | Remaining startup cost unisolated | Preserve independent artifact lane | Reacquired | Unknown | Scoped startup passes | AOT and independent startup thresholds |

Rooted counts now identify requested tier routing in one catalog, not separate
catalog identities; a baseline-routed call may use a just-published version.
A JIT-routed call requires completed profitable version publication. Borrowed
calls use the same catalog and remain outside rooted entry accounting. Static
removed-load facts do not measure CPU saved. Trace counts remain zero for these
workloads, despite publication; this is the next confirmed architecture gap.

Source startup's dependency median is 18.571000 ms, range 17.940000–19.094000, sample
SD 0.419724; lowering median 8.481000 ms, range 8.372000–8.686000, sample SD 0.128997.
Internal listener and inclusive diagnostic clocks do not prove application-ready,
first-response, steady-state, throughput, p95, CPU or memory acceptance. All those
full metrics and Node ratios remain unknown. Five rounds show variation without
establishing causal speed change or complete uncertainty bounds. Earlier producers
are historical. The full goal stays active; no Node comparisons ran.


## Native trace integration checkpoint

Previous checkpoint classification: progress. The remaining confirmed architecture
gap was metadata-only trace publication behind native execution. Trace preparation
now builds an executable function version in the existing catalog and publishes
its plan only with that version. Plans pin their exact checked program, including
lazy plan admission. Bounded region entry checks its remaining suffix quantum once;
ordinary native operations still debit/commit per instruction. Unsupported regions
and insufficient quantum retain the exact checked cursor and ordinary fallback.
The separate checked trace executor/scalar lambda/cursor metadata were retired.

[Design](../design/vj-native-trace-integration-2026-10-14.md) defines lifetimes,
failure modes, register reloads, nonallocating/reference boundaries, retirement,
monotonic publication, migration and acceptance. Scalar-only JIT publication cannot
downgrade trace code; a trace version with scalar reuse also satisfies lower JIT
capability in the same owner. Native control/frame ABI changed, emitter version3
rejects old version2 into checked fallback, and fresh artifacts were acquired.
Cost-profile schema v4 reports completed native trace suffix instructions rather
than the retired checked-trace counter. No compatibility adapter or new backend.

Current binary SHA-256: `d828c19f95344d1d5000091afffc8df6344909bf005e39e253a01eadad1653d3`.
Evidence: `evidence/native-trace-integration-20261014T144758Z/`.
Fast/Safe product, scheduler/GC, owner/compiler-owner/middleware and full Blog GA
pass. Strengthened final Fast/Safe image/empty-region tests pass without changing
production bytes. Standalone profiler tests pass -O2 and -O2 -DNDEBUG with
always-active setup/requirements and full output reads. C++ review has no unresolved
findings. Retained implementation compile failures and profiler-fixture stack/
stale-expectation failures are separately explained, including LLDB/raw JSON.
Runtime clock semantics were not changed to make those fixture assertions pass.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Current scalar/trace/cursor/lifecycle fixtures | Same catalog/checked owner; native full-region2 and middle suffix1; quantum1 Handoff leaves budget/state untouched; ordinary scheduler recovers result 42 in 3 turns; image ABI2 rejects; ratios unknown | Always-active Fast/Safe and C++ review | Metadata trace sat after native; partial entry/budget/ABI had to share native cursor contracts | Private executable trace version; suffix guards, canonical commits, atomic ordered publication, ordinary checked fallback | Implemented/reviewed/verified | Removes repeated in-region zero-budget polls; net benefit unknown | Scoped trace, fallback and image checks pass | Full trace/cancellation/GC/host/AOT matrix and performance thresholds |
| Blog 1.0.0 ordinary source, five 65-response rounds | 325 validated responses; each 564 completed native trace instructions, two compiled/published trace versions, one JIT publication; repeated baseline functions zero; ratios unknown | Linked raw v4 profiles/traces and complete response/database/shutdown oracle | Native trace previously had no product execution path | Native specialization in existing catalog; no checked trace duplicate | Reacquired | Actual execution established; throughput/p95/CPU/memory unknown | Scoped requests/shutdown pass | Broader native specialization and complete replacement correctness |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes plus expected429;83967 completed native trace instructions; eight compiled/published trace versions, eleven JIT publications; four collection attempts; SQL unchanged, exit zero; ratios unknown | Linked long acquisition with current binary/source/package/config/SQL identities | Earlier metadata publication was insufficient; unsupported regions and broader costs remain | Preserve real limiter/GC workload and exact commit/fallback boundary | Reacquired | Unknown beyond verified lowering/execution | Request/GC-boundary/shutdown scope passes | All independent performance thresholds and wider semantic coverage |
| Current source-cold, five rounds | Internal listener median 47.136000 ms, range 44.208000–48.213000, sample SD 1.615392; ratios unknown | Current separate source startup, cache/adjacent artifact disabled | Admission/lowering persists; overall change not causally isolated | Preserve independent source lane | Reacquired | Unknown | Health/schema/header/shutdown pass | Full application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 10.796000 ms, range 10.413000–11.118000, sample SD 0.302272; ratios unknown | Same current startup cohort and fresh artifact hash | Artifact work remains unisolated | Independent checked-artifact lane and fresh producer | Reacquired | Unknown | Scoped startup pass | Optional AOT and startup thresholds |
| Current optional profiler unit | Full Dispatch 50, Call 20, ten clock reads; function0 CPU 40/function1 CPU 30; period 1 three sampled scopes/six reads; values are deterministic test ticks, all performance ratios unknown | Standalone clang -O2/-DNDEBUG tests, retained stack trace and raw JSON | Large stack fixtures and stale pre-Call/pre-all-phase expectations invalidated unit acceptance | Heap-owned diagnostic fixtures, exact clock model, full-stream reads, always-active requirements | Repaired/verified | Test reliability only | Both standalone modes pass | No runtime speed/memory claim from synthetic ticks |

Source dependency median is 18.415000 ms, range 17.324000–18.641000, sample SD 0.585878;
lowering median is 8.072000 ms, range 7.818000–8.498000, sample SD 0.310759. These are
internal instrumented startup attribution, not complete end-to-end acceptance.
The completion observer counts only successful native region suffixes in rooted
calls; it excludes partial regions, failures and borrowed native calls. It does
not count validated responses or prove all trace instructions everywhere. Routing
and publication counts are not independent code-tier timing metrics.

Guard/resume/diagnostic overhead can offset saved polls. No causal overall speed
improvement, CPU/memory savings or complete uncertainty interval is claimed.
Five rounds expose variation. All full ready/first-response, throughput,p95,CPU,
memory and Node ratios remain unknown; earlier producers are historical. This
closes the representative dormant-trace path gap but does not establish all-five
or full replacement correctness. The full goal stays active; no Node comparisons.

## Synchronous native preparation retry checkpoint

Current binary SHA-256: `55766e09a99e237a82de3d4d5bb51988c13b2d24a81c46cf1f0d7c781207fa80`. Earlier binary cohorts are historical.
Evidence: `evidence/tier-preparation-retry-20261014T152936Z/`; exact linked acquisitions, source identities,
commands and raw streams are retained. The pre-change always-active regression
failed at the recovery requirement; final Fast/Safe product tests, guarded build,
owner/compiler-owner/middleware and full Blog GA pass. C++ review has no unresolved
findings within the explicitly bounded catalog/native-emitter scope; static
analyzers are unavailable.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Same-generation baseline/AOT allocation fixtures | Three recovery modes pass; shared catalog and retirement checks pass; ratios unknown | Red before change, final Fast/Safe, reviewed delta | Allocation exception permanently consumed attempt eligibility; AOT consumed eligibility before baseline prerequisite | Roll back allocation-failed attempt under existing mutex; obtain prerequisite before AOT attempt | Implemented and scoped verified | Recovery availability; steady-state benefit unknown | Catalog and native-emitter allocation recovery pass | Lazy plan/deferred body and background worker recovery |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; 8952 native runs/47 handoffs per round; ratios unknown | Linked current raw profiles, response/header/SQL/shutdown oracle | Recovery defect is fault-dependent; healthy workload does not measure its incidence | Preserve ordinary path and exact current binary identity | Reacquired | Unknown | Five scoped response/SQL/shutdown rounds pass | Full correctness and independent throughput/p95/CPU/memory acceptance |
| Same package, distinct configured GC-policy window | 2049 validated responses; ratios unknown | Linked long acquisition and exact configuration | Separate lifecycle/GC representative evidence required after binary change | Repeat full limiter and database oracle | Reacquired | Unknown | Long response/SQL/shutdown scope passes | All independent performance thresholds |
| Current source-cold, five rounds | Internal listener median 47.282 ms, range 46.439–50.582, sample SD 1.963182; ratios unknown | Separate instrumented source lane | Dependency and lowering still dominate admission attribution | Keep source lane distinct | Reacquired | Unknown | Health/header/schema/shutdown scope passes | Complete application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median 10.775 ms, range 10.629–11.210, sample SD 0.251316; ratios unknown | Current GA artifact producer and separate startup acquisition | Artifact startup independent from source lane | Preserve artifact identity and checked fallback | Reacquired | Unknown | Scoped artifact startup passes | AOT and startup threshold acceptance |

Source dependency median 18.447 ms (18.136–19.780; sample SD 0.718894),
lowering median 8.650 ms (8.298–8.889; sample SD 0.231742). These are
instrumented internal attribution values, not end-to-end performance acceptance.
Five rounds expose variation; confidence intervals and net improvement unknown.
Full ready/first-response, throughput, p95, CPU, memory and Node ratios remain
unknown. No new Node comparisons were run.

Review confirmed the next recovery root cause: `ensure_function_plan` caches OOM
as a terminal plan error. This patch does not certify that prerequisite. Inspect
partial builder mutation and define rollback at that publisher before removing
its permanent OOM state. Completed background futures also need distinct recovery
verification. The full goal remains active, independently of ancillary .env work.

## Transactional lazy-plan allocation recovery checkpoint

Current GA-produced binary SHA-256: `5c038b28a35b79b13c0b4760bc12171073b7e6c31c9b58539d3c4618666ed466`. Earlier cohorts are historical.
The guarded pre-GA build produced `a3e1cdbcf40e883691d5ae5c686717c0608b1e7dd3af3bc41f6ceafcb241c485`;
both identities are retained. All linked acquisitions use the current GA producer,
and final-binary owner/compiler-owner/middleware checks were rerun successfully.
Evidence: `evidence/lazy-plan-retry-20261014T153800Z/`, exact acquisition links, source identities,
scoped diffs, full streams, regression and identity-audit failure, review and hashes.
Pre-change Fast fails recovery. Final Fast/Safe, Safe scheduler/GC, guarded
product build and full Blog GA pass. Review has no unresolved findings; static
analyzers unavailable.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Checked generation plan/AOT/shared-cell fixtures | 26 plan, 185 AOT, four bitmap failing allocation points recover in Fast/Safe; four concurrent readers share one plan; original catalog retained; ratios unknown | Red regression, final always-active sweeps and review; high confidence within fixture | OOM cached as permanent plan rejection; bitmap attempted before construction completed | Local metadata construction, completed cache publication, allocation-free OOM cleanup and typed rethrow | Implemented and verified | Recovery availability; net performance unknown | Scoped plan/AOT/ownership recovery passes | Deferred-body/background recovery and full tier/GC/host/cancellation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; ratios unknown | Current binary/source/package/env/SQL identity and complete oracle | Fault recovery does not establish healthy workload speed | Ordinary source path and fresh acquisition | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Independent throughput/p95/CPU/memory and complete correctness |
| Same package, distinct configured GC-policy window | 2048 successes plus expected429 = 2049 validated; 368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Exact current long-window configuration and raw profile | Lifecycle/GC evidence must follow current generation | Full limiter and SQL oracle | Reacquired | Unknown | Response/SQL/shutdown scope passes | All performance thresholds |
| Current source-cold, five rounds | Internal listener median48.851 ms, range47.131–51.635, sample SD2.094824; ratios unknown | Separate source lane, cache/adjacent artifact disabled | Dependency/lowering persist as startup attribution costs | Preserve source identity and lane | Reacquired | Unknown | Health/schema/headers/shutdown pass | Full ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.293 ms, range10.864–11.480, sample SD0.273698; ratios unknown | Current GA artifact producer and hash | Artifact lane independent from source admission | Separate checked-artifact startup | Reacquired | Unknown | Scoped artifact health/shutdown pass | Optional AOT and startup thresholds |

Dependency median19.121 ms, range18.298–19.997, sample SD0.709173; lowering
median8.318 ms, range8.094–8.615, sample SD0.192425. These are instrumented
internal attribution values. Five rounds show variation; full end-to-end ready,
first-response, uncertainty intervals,throughput,p95,CPU,memory and Node ratios
remain unknown. No causal speed claim or new Node comparisons.

FunctionPlan construction publishes no partial executable. Valid independent
prerequisites survive outer OOM; the original typed exception reaches its owner.
Shared-cell metadata publishes only complete construction. Failed user tasks
are not automatically rerun. Scheduler/root/value/cursor/effect contracts remain
shared. Next investigate completed background compilation futures that gate
subsequent admission after failed optional preparation: reproduce worker OOM and
transient prerequisites, distinguish retryable failure from structural/no-profit
rejection, then change the task lifecycle. Deferred-body recovery is also not
certified by this plan-only fixture. The full goal remains active.

## Background tier recovery checkpoint (verified 2026-10-15 local time)

Current GA-produced binary SHA-256: `ea7de66bce35c0d604de385265e28be3e89c3274d3078acd497f37f4d9ef7273`. Pre-GA build identity is separately
retained. Earlier binary cohorts and the intermediate pre-drain/pre-publication-
recheck results are historical. Evidence: `evidence/background-tier-retry-20261014T155354Z/`; exact
current acquisition links, scoped source identities/diffs, commands, raw
responses/profiles/traces, failure output and C++ review are retained.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Same checked generation background baseline/JIT/trace fixtures | Three worker OOM modes recover; two pending-baseline hot tiers recover; terminal JIT/trace rejected without new jobs; same catalog/program and exact quota releases; ratios unknown | Red failure, final always-active Fast/Safe and review; high confidence in covered interleavings | Valid void futures permanently vetoed retries; newly enabled baseline reaping required synchronized teardown/observation | Typed shared-future completion, ready-only reaping, mutex snapshots/unlocked drain, publication read after completion | Implemented/reviewed/verified | Restores optional promotion after transient failure; net healthy-workload benefit unknown | Scoped recovery/lifetime/terminal-suppression checks pass; 64 destruction stress rounds plus paused fixtures | Native memory failures reported as untyped errors, deferred bodies, full concurrency/GC/effect/cancellation/AOT matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Linked current binary/source/package/env/SQL identity and oracle | Fault-recovery checks alone are insufficient product evidence | Reacquire ordinary path after final change | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Full replacement correctness; throughput,p95,CPU,memory |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Exact current workload/config/SQL hashes and raw profiles | Lifecycle evidence must use current producer | Full limiter/database oracle | Reacquired | Unknown | Response/SQL/shutdown scope passes | All independent performance thresholds |
| Current source-cold, five rounds | Internal listener median47.360 ms, range46.568–48.830, sample SD0.961250; ratios unknown | Separate source lane with cache/adjacent artifacts disabled | Dependency/lowering persist as startup attribution costs | Separate source identity | Reacquired | Unknown | Health/schema/headers/shutdown pass | Full ready/first-response startup acceptance |
| Fresh checked artifact, five rounds | Internal listener median10.721 ms, range10.320–11.032, sample SD0.312123; ratios unknown | Fresh GA producer and artifact hash | Artifact startup is independent of source lane | Separate checked-artifact startup | Reacquired | Unknown | Scoped artifact health/shutdown pass | Optional AOT and startup thresholds |

Dependency median18.259 ms, range17.886–18.902, sample SD0.377412; lowering
median8.284 ms, range8.140–8.342, sample SD0.086538. These are internal
instrumented attribution values. Five rounds expose variation; uncertainty
intervals and full application-ready/first-response,throughput,p95,CPU,memory
and Node ratios remain unknown. No causal healthy-workload speed claim.

Worker allocation/pending-prerequisite results are retryable; structural/no-profit
and successful/retired jobs settle. Reaping never waits on a compiler. Task
quota release does not imply future readiness; new admission waits for actual
completion by polling, not blocking. Teardown copies futures under their task
mutex and waits without locks. The publication snapshot follows completion
synchronization to avoid losing a just-published baseline. All code versions
retain the one checked/value/scheduler/root/effect/fallback contract. C++ review
passes; clang-tidy/cppcheck unavailable and no race-detector acceptance claimed.

Next investigate native code memory/admission errors that return untyped strings:
without typed failure disposition the coordinator cannot distinguish capacity
pressure from structural rejection. Deferred-body allocation recovery remains
unverified. Full replacement correctness is still incomplete, so Node comparisons
remain disabled and the full goal remains active.

## Native capacity status checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `69f192cb50c4b2574245a41dc90313ae19cb21c432c9b7cf388015529ee09cf0`. Pre-GA producer identity is
separately retained; older producers are historical. Evidence:
`evidence/native-capacity-error-20261014T161714Z/`, including source/vendor identities, scoped diff,
red extracted status policy, all raw checks, linked acquisitions and review.
Final Fast/Safe product, guarded build, final-binary owner/compiler-owner/
middleware and Blog GA pass. No unresolved scoped C++ findings; static
analyzers unavailable.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Native status and actual AsmJit error callback fixtures | Ok/explicitOOM/structural rejection distinguished; OOM preserves prior diagnostic; existing allocation/fallback/retirement fixtures pass; ratios unknown | Red policy failure, final always-active Fast/Safe, source audit and review; high confidence in explicit status boundary | Explicit AsmJit OOM became string rejection; label errors could hide original resource failure | Shared typed OOM boundary and emitter-local handler installed before checked attachment | Implemented and scoped verified | Promotion can use existing resource-failure recovery; net performance unknown | Explicit status/callback classification passes | Actual OS exhaustion, resource statuses other than OOM, deferred body and complete correctness matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; ratios unknown | Exact current binary/source/package/env/SQL identities and complete response oracle | Fault classification tests do not establish ordinary-path parity | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Full correctness and independent throughput,p95,CPU,memory acceptance |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429; ratios unknown | Current long-window config/SQL/profile identities | Lifecycle evidence must use current producer | Repeat full limiter/database oracle | Reacquired | Unknown | Response/SQL/shutdown scope passes | Full performance and memory acceptance |
| Current source-cold, five rounds | Internal listener median49.626 ms, range48.155–51.982, sample SD1.734500; ratios unknown | Separate source lane, cache/adjacent artifact disabled | Dependency/lowering remain startup attribution costs | Separate source identity/lane | Reacquired | Unknown | Health/schema/headers/shutdown pass | Full ready/first-response startup acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.244 ms, range10.792–11.637, sample SD0.416230; ratios unknown | Current GA producer and artifact hash | Artifact startup independent from source lane | Separate checked-artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown pass | Optional AOT and startup thresholds |

Dependency median19.505 ms, range18.614–20.996, sample SD0.866512; lowering
median8.684 ms, range8.378–9.024, sample SD0.232789. These are internal
instrumented attribution values. Five rounds show variation; confidence
intervals, full application-ready/first-response,throughput,p95,CPU,memory
and Node ratios remain unknown. No causal speed claim or new Node comparison.

A single internal native status boundary covers shared encoding, attachment,
initialization, flatten/fixup, relocation, protected copy, executable allocation
and serialized admission. Explicit OOM propagates as existing bad_alloc before
error-string allocation. Structural rejection retains the first diagnostic.
The handler outlives its assembler and does not escape to CodeHolder. Existing
RAII unwinds private mappings; generated ABI/canonical cursor/root/effect
contracts are unchanged. The red test follows helper extraction of the original
status-to-string policy, not a host-exhaustion experiment.

Next inspect deferred-body construction and its publication/rollback failure
contract, then reconcile the complete replacement correctness matrix. Actual OS
exhaustion and untyped resource statuses remain separate evidence gaps. The full
goal remains active; Node comparisons stay disabled.


## Canonical source body transaction checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `6ba0764ae75e8a067757f4bf0399f644a1705ff9c119bdb9776b1bf357b8c9cd`. Pre-GA identity is
separately retained; older producer cohorts are historical. Evidence:
`evidence/source-body-transaction-20261014T163825Z/`, including before-source,
scoped and cumulative diffs, source identities, red failure, current raw checks,
C++ review, linked acquisitions and verified SHA-256 manifests. Final Fast/Safe,
guarded build, final-binary owner/compiler-owner/middleware and Blog GA pass.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Canonical source lazy String body with private literal/capture resources | 20 publication allocation failures recover; two root-row failures preserve both rows; alias and structural rejection pass; ratios unknown | Red partial-resource failure, final always-active Fast/Safe and C++ review; high confidence in scoped source publisher | Literal/capture append and body replacement preceded allocating preparation; root rows committed separately | Prepare relocated body/snapshot/roots/additions; reserve first; one nonallocating canonical commit | Implemented and scoped verified | Prevents partial canonical state and duplicate resources on retry; net performance unknown | Resource counts, roots, lazy body and snapshot retained on OOM; retry publishes exactly once | Component call-site activation, lowering registry retry/settlement, full deferred-pipeline correctness |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each 8952 native runs/47 handoffs; ratios unknown | Exact current binary/source/package/environment/SQL identities and raw oracle | Publisher unit evidence alone does not establish ordinary-path behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/logical SQL/shutdown pass | Full replacement correctness and throughput,p95,CPU,memory |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current configuration/SQL/profile and binary identities | Lifecycle acquisitions must use current producer | Full response/limiter/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown checks pass | All independent performance thresholds |
| Current source-cold, five rounds | Internal listener median46.689 ms, range45.740–48.523, sample SD1.204441; ratios unknown | Separate source lane, cache and adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source identity and acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown pass | Full application-ready/first-response startup acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.220 ms, range10.431–11.463, sample SD0.449864; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup independent of source lane | Separate checked-artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown checks pass | Optional AOT and independent startup thresholds |

Dependency median18.014 ms, range17.653–18.664, sample SD0.437663; lowering
median8.658 ms, range8.418–8.896, sample SD0.171601. These are internal
instrumented attribution values. Five rounds show variation; uncertainty
intervals, complete application-ready/first-response,throughput,p95,CPU,memory
and Node ratios remain unknown. No causal speed claim or new Node comparison.

Canonical source publication now prepares additions rather than copying the
whole existing pool. Literal append stages aliased input before reserve. Existing
source/facts mutex order covers the transaction; only capacity and empty index
scaffolding may change after failed preparation. Final moves/swaps/trivial inserts
commit resources, root rows, canonical body and immutable snapshot without
allocation. This adds no selector, compatibility adapter or second runtime.

Next fix deferred lowering job settlement: registry code converts bad_alloc
into permanent cached errors, and separate body/resource map insertions can fail
before promise settlement. Component activation has its own publication ordering
and remains unverified. This source transaction does not certify those owners.
Full replacement correctness remains incomplete, Node comparisons stay disabled,
and the full goal remains active.


## Deferred job settlement checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `431ca82db4f3b33b7ed62650c06a92da01fe6a3d9bbdfc0ba3689ddc9cb21681`. Pre-GA identity is
retained separately. Prior producer cohorts are historical. Evidence:
`evidence/deferred-job-settlement-20261014T165341Z/`, containing two red failures,
exact red/before-source snapshots, current scoped/cumulative diffs and source
identities, raw checks, C++ review, seven linked acquisitions and verified
SHA-256 manifests. Final Fast/Safe, guarded product, final-binary owner/compiler-
owner/middleware, full Blog GA and package invalidation pass.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Authenticated registry and direct-source deferred body jobs | Two publication and ten admission allocation failures recover; diagnostic OOM, structural caching,16 four-reader rounds,epoch ABA,canonical resource race pass; ratios unknown | Two retained red failures, final always-active Fast/Safe and reviewed concurrency fixtures; high confidence in tested boundaries | OOM became permanent cached error; independent body/resource maps partially published before promise settlement; same-body publication race returned private resources | Shared LoweringJob settlement; original OOM ready before identity-matched eviction; one body/resource map entry; use winning canonical resources | Implemented and scoped verified | Allows transient-failure retry without incomplete publication or duplicate successful lowering; net performance unknown | Covered OOM/settlement/lifetime/identity checks pass | Component body/call-index activation and full deferred pipeline acceptance |
| Current checked package invalidation fixture | Two source mutations reject stale packages; explicit v2 artifact remains immutable; ratios unknown | Current binary, retained source/artifact/log/trace acquisition | Generation updates must not expose stale bodies or erase replacement jobs | Prepare generation entry before invalidating old indices; epoch and job identity checks | Implemented/reacquired | Unknown | Scoped product invalidation and unit ABA pass | Full package/artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Exact current binary/source/package/environment/SQL identities and raw oracle | Recovery fixtures alone do not prove product behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Full replacement correctness and throughput,p95,CPU,memory |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current workload/configuration/SQL/profile identity | Lifecycle evidence must use current producer | Full response/limiter/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown checks pass | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median47.869 ms, range46.687–48.737, sample SD0.883732; ratios unknown | Source lane with cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown pass | Full application-ready/first-response startup acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.187 ms, range10.417–11.488, sample SD0.408528; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup independent of source lane | Separate checked-artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown checks pass | Optional AOT and startup thresholds |

Dependency median18.111 ms, range17.838–18.658, sample SD0.330888; lowering
median8.394 ms, range8.121–8.584, sample SD0.174400. These are instrumented
internal attribution values. Five rounds show variation; uncertainty intervals,
full application-ready/first-response,throughput,p95,CPU,memory and Node ratios
remain unknown. No causal healthy-workload speed claim or new Node comparison.

Source and registry now share promise settlement, without detached work or an
automatic retry loop. Success/structural outcomes remain generation-owned. OOM
(including diagnostic allocation) settles the original shared exception before
evicting only that indexed job under its mutex. Existing waiters retain the
failed job; later callers may start a new owner. Body/resources commit in one
map entry. A matching-body race returns already-canonical resources. Generation
storage is prepared before prior indices are removed. No extra eligibility
cache, selector, compatibility adapter or runtime is introduced.

Next repair component deferred-body activation: it currently exposes body and
certificate state before all root/local/call-index preparation finishes. Stable
site tables have their own allocation/publication ordering. This job-settlement
checkpoint does not certify those boundaries. Full replacement correctness is
still incomplete, Node comparisons remain disabled, and the full goal is active.


## Component body activation checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `6d5efad1c23c0d581e2375de506084a70af39ddce02a47199158cedf8e642bf7`. Pre-GA identity is
retained separately; earlier producer cohorts and pre-sentinel outputs are
historical. Evidence: `evidence/component-body-activation-20261014T171204Z/`,
including retained red/intermediate failures, source snapshots/diffs/identities,
raw checks, review, seven linked acquisitions and verified SHA-256 manifests.
Final Fast/Safe, guarded product, final-binary owner/compiler-owner/middleware,
Blog GA and package invalidation pass.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Stable site tables and projected checked deferred body | 14 site and50 activation/plan OOM points recover; three call kinds execute to42; canonical pointer and retained closure authority pass; ratios unknown | Red object retention/snapshot-bound failures, final always-active Fast/Safe and reviewed projection fixture; high confidence in tested boundaries | Incremental index writes and body/certificate publication preceded allocating preparation; begin/end used different snapshots; copied closure flags became stale | Batch site preparation; one component activation commit/certificate marker; canonical source snapshot reuse; retained-snapshot sentinel; shared atomic closure fact | Implemented and scoped verified | Removes per-site initial whole-index copies and partial activation; net performance/memory effect unknown | OOM/retry/identity/lifetime/three-kind execution checks pass | Full AST/package parity, coherent shared-local body/capture reads and wider sharing/concurrency |
| Current package invalidation fixture | Two source mutations reject stale packages; explicit v2 artifact remains immutable; ratios unknown | Current binary and retained sources/artifacts/traces/logs | Runtime change needs current artifact lifecycle evidence | Reacquire product invalidation | Reacquired | Unknown | Scoped product invalidation passes | Full package/artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Exact current binary/source/package/environment/SQL identities and complete oracle | Unit activation evidence alone does not establish product behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Complete replacement correctness and throughput,p95,CPU,memory |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current configuration/SQL/profile/producer identities | Lifecycle evidence must use current producer | Full response/limiter/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown passes | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median45.629 ms, range45.282–48.523, sample SD1.486301; ratios unknown | Source lane with cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown pass | Full application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median10.729 ms, range9.995–10.896, sample SD0.355863; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup independent of source lane | Separate checked-artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown pass | Optional AOT and startup thresholds |

Dependency median17.723 ms, range17.411–18.379, sample SD0.379354; lowering
median8.362 ms, range8.197–8.606, sample SD0.181261. These are internal
instrumented attribution values. Five rounds show variation; uncertainty
intervals, full application-ready/first-response,throughput,p95,CPU,memory
and Node ratios remain unknown. No causal speed claim or new Node comparison.

Activation now prepares arrays and all site batches before map insertion and
nonallocating commit. Index-before-deferred lock order matches artifact readers.
Certificate body publishes last; plan admission requires it even when source
publication is already complete. The obsolete separate index admission API is
removed. Source snapshot/root publication is reused, avoiding the second body
copy and root-row copies. Stable pointees remain component-owned; batch resize
publishes once. Iterator bounds remain attached to their retained snapshot.
Descriptors/certificates/plans share atomic closure authority instead of copying
a flag that can change after deferred caller activation.

Next investigate the shared-local scanner: capture snapshot acquisition and raw
mutable source-body instruction iteration lack one coherent publication view.
This is a confirmed source-boundary gap, not a reproduced race-detector result.
Wider closure/sharing/lifecycle and the full replacement correctness matrix
remain incomplete. Node comparisons stay disabled; the full goal remains active.


## Shared-local owner checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `0c06e9ed0f917bb088fd413d0cd2feb4991ab70d1324e028d9d116e66ff2d467`. Pre-GA and failed producer identities remain separate historical evidence. Evidence: `evidence/shared-local-owner-20261014T173421Z/`, including the red provisional-cache regression, global identity and artifact failures, exact source snapshots/diffs/identities, raw checks, review, current five fresh capture acquisitions, seven Blog/startup/GC acquisitions and verified SHA-256 manifests. Final Fast/Safe, guarded product, final-binary owner/compiler-owner/middleware/shared-capture, Blog GA and package invalidation pass.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Canonical shared-local source owner and projected deferred component | One bitmap allocation failure recovers; lazy fact rejection/retry and publisher/reader lock synchronization pass; source/target directions checked; ratios unknown | Retained red and always-active Fast/Safe plus C++ review; high confidence in tested boundaries | Raw body scans and separately copied captures lacked coherent publication; lazy zero bitmap became permanent frame facts | Read canonical captures/body under source publication mutex; immutable lexical incoming capture metadata; cache complete bitmap only | Implemented and scoped verified | Removes whole capture copy and runtime-site scan; net performance/memory unknown | Covered OOM/output/concurrency/cache checks pass | Wider sharing/async/lifecycle and full correctness gate |
| Real sharedCaptureOwner entry/factory source identities | Five current fresh source/build/artifact rounds;1,500 asserted iterations per execution lane; ratios unknown | Current producer hash and complete fixture/artifact records; high confidence for covered cases | Global lambda queried a moved-from identity map; empty optional artifact frame was mistaken for complete zero shared bits | Resolve maps in retained lowering context; absent frame demands canonical complete-body bitmap | Implemented and scoped verified | Correct global/nested/independent closure identity and cell storage; speed unknown | Full unchanged fixture passes source and explicit artifact | Earlier historical SSA anchor mismatch remains unexplained; wider package matrix |
| Current checked package invalidation fixture | Two source mutations reject stale packages; explicit v2 artifact remains immutable; ratios unknown | Current producer and retained source/artifact/traces/logs | Runtime change needs current package generation evidence | Reacquire ordinary invalidation | Reacquired | Unknown | Scoped invalidation passes | Full artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Current binary/source/manifest/environment/SQL identities and raw oracle | Unit metadata checks alone do not prove backend behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown pass | Complete correctness and throughput,p95,CPU,memory |
| Same package, distinct configured GC-policy window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current producer/configuration/profile/SQL identities | Lifecycle evidence must use current producer | Full limiter/response/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown passes | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median48.888 ms, range46.577–50.285, sample SD1.698118; ratios unknown | Source lane with cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown pass | Full application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.781 ms, range11.006–11.851, sample SD0.420261; ratios unknown | Current GA producer and fresh artifact identity | Artifact startup independent of source lane | Separate artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown pass | Optional AOT and startup thresholds |

Dependency median18.919 ms, range18.194–19.179, sample SD0.442915; lowering median8.358 ms, range8.076–8.436, sample SD0.174886. These are internal instrumented attribution values. Five rounds show variation; uncertainty intervals, full application-ready/first-response,throughput,p95,CPU,memory and Node ratios remain unknown. No causal healthy-workload speed claim or Node comparison.

Canonical source publication is now the shared-local authority; immutable checked lexical facts cover incoming lazy lambda captures before creator execution. No live site table scan, whole capture copy, provisional bitmap padding, new selector or second runtime remains in this owner. The retained context fixes global identity-map lifetime. Hydration trusts serialized sharing only for a present frame; missing demand-driven frames derive the same canonical facts as source. The earlier anchor mismatch remains an unexplained historical failure; final fresh acquisitions pass but no causal anchor fix is claimed.

Next repair the confirmed allocating `snapshot_function`/`executable_body` noexcept boundary: an allocation failure can terminate before typed OOM settlement and retry. Define that boundary and acceptance before implementation. Wider closure/sharing/cancellation/GC/host-effect acceptance remains incomplete. Node comparisons stay disabled and the full goal stays active.


## Complete-body lookup checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `defe76cd28fae5ae1c965da862efda6405bf3762c893b7ca92d1b28861d33bc9`. Earlier source, build and producer cohorts are historical. Previous goal turn was verified progress; current baseline matched its producer before edits. Evidence: `evidence/complete-body-lookup-20261014T175813Z/`, including a retained red SIGABRT, source snapshots/diffs/identities, primary design sources, review, affected suites, four-lane fresh capture acquisitions, seven Blog/startup/GC acquisitions and verified manifests.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Checked lazy/eager/materialized/invalid body lookup | Budget-zero queries survive and preserve canonical pointer identity; ratios unknown | Red Fast ABRT, green always-active Fast/Safe and C++ review; high confidence for covered seam | Allocating lazy declaration snapshot escaped through noexcept and terminated before typed failure settlement | Return complete body capability only; declaration remains in existing certificate; delete snapshot API | Implemented and scoped verified | Removes provisional table allocation/copy; net speed/memory unknown | Covered allocation/lifetime/publication and existing retry checks pass | Wider concurrent generation/full runtime correctness |
| Affected async/native/environment/root owners | Scheduler and GC Safe suites pass; ratios unknown | Guarded retained current suite outputs | Capability distinction affects code demand and frame consumers | Demand complete caller before plans/sites; keep lazy closure target declared; validate target slots at invocation | Implemented and scoped verified | Prevents allocation from noncompiling lookup; net performance unknown | call/await/spawn/environment/native/root coverage passes | Full cancellation/GC/host-effect matrix and platforms |
| Real sharedCaptureOwner entry/factory hashes | Five fresh acquisitions;1,500 asserted iterations per execution lane: source,artifact,AOT source,AOT artifact; ratios unknown | Current producer, exact commands, fixture/package bytes and raw oracle | Artifact/AOT all-body demand must account for absent code capability | Materialize null bodies at artifact boundary; same unchanged semantic oracle | Implemented and reacquired | Unknown | Independent ordinary and optional AOT capture cases pass | Full AOT representative Blog and performance acceptance; earlier unexplained anchor failure |
| Current package invalidation fixture | Two mutations reject stale packages; explicit v2 artifact remains immutable; ratios unknown | Current producer and retained source/artifact/traces/logs | Package results require current runtime evidence | Reacquire ordinary invalidation | Reacquired | Unknown | Scoped invalidation passes | Full artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Current producer/source/manifest/environment/SQL hashes and full oracle | Unit lookup evidence alone does not establish backend behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown passes | Complete correctness and throughput,p95,CPU,memory |
| Same package, distinct configured GC window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current producer/configuration/profile/SQL identity | Lifecycle evidence must use current producer | Full limiter/response/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown passes | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median49.828 ms, range47.821–50.266, sample SD1.182818; ratios unknown | Cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown passes | Full application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.799 ms, range11.472–11.907, sample SD0.163780; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup is independent of source lane | Separate artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown passes | Optional AOT startup and thresholds |

Dependency median18.834 ms, range18.559–19.318, sample SD0.319481; lowering median8.417 ms, range8.264–8.478, sample SD0.097065. These are instrumented internal attribution values; five rounds report variation. Uncertainty intervals, full ready/first-response,throughput,p95,CPU,memory acceptance and all Node ratios remain unknown. No causal speed claim or new Node comparison.

Lazy declaration copying is removed from the execution seam. Existing certificates own declared identity; completed immutable body pointers alone grant executable capability. Caller plans precede body consumption; closure creation does not force a callee body. Artifact publication demands every missing body. The source snapshot recheck preserves pointer identity if a publication races the first read. No eager declaration cache, adapter, selector or duplicate runtime was introduced.

Next investigate the confirmed multi-package primary-owner optional access in component build: `declared_primary.value_or(*single_package)` evaluates the dereference even when a declared primary exists and `single_package` is empty. The current Blog gate does not prove that optional precondition is respected. Repair this at owner selection with a direct multi-package regression; define the boundary before implementation. Full original replacement goal remains active. Wider typed semantic portability, lifecycle/cancellation/GC/host effects and independent metric gates remain incomplete; Node comparisons stay disabled.


## Primary package selection checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `542755e0a1437da79ff27d6750e22dc537289a8159f5780b04666c29d07edd8f`. Previous producer cohorts and temporary hardened configurations are historical/distinct. The prior goal turn was verified progress; its producer hash matched the pre-edit baseline. Evidence: `evidence/primary-package-selection-20261014T181429Z/`, with diagnostic red/green, LLDB stop/backtrace, exact source snapshots/diffs/hashes, primary research source, review, ordinary checks, five fresh four-lane capture acquisitions, seven linked representative acquisitions and verified manifests.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Projected complete two-package owners and primary identity matrix | Seven actual freeze/session cases pass; ratios unknown | Hardened red SIGTRAP and LLDB component-build caller, hardened green, ordinary Fast/Safe, C++ review; high confidence for tested boundary | value_or eagerly evaluated the empty unique-package optional despite an explicit primary | Conditional selection evaluates only the branch whose presence was proven; membership checks retained | Implemented and scoped verified | Removes invalid access; net performance unknown | Both explicit primaries/reordered mappings and implicit unique primary execute; missing/foreign/empty cases reject | Full semantic/package identity matrix beyond projected owners |
| Real sharedCaptureOwner source/factory identities | Five fresh source/artifact/AOT-source/AOT-artifact acquisitions;1,500 validated iterations per execution lane; ratios unknown | Current producer and exact fixture/package hashes, commands and raw oracle | Unit owner selection does not establish imported language behavior | Reacquire full unchanged global/nested/separate capture fixture through product commands | Reacquired | Unknown | All four distinct execution lanes pass | Wider package grammar/AOT acceptance; unrelated earlier anchor failure remains unexplained |
| Current checked package invalidation fixture | Two source mutations reject stale packages; explicit v2 artifact immutable; ratios unknown | Current producer, retained sources/artifacts/logs/traces | Package results require current identity/lifecycle evidence | Reacquire ordinary invalidation | Reacquired | Unknown | Scoped invalidation passes | Full artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Current producer/source/manifest/environment/SQL identity and complete oracle | Projected metadata tests alone do not prove backend behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown passes | Complete correctness and independent throughput,p95,CPU,memory |
| Same package, distinct configured GC window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current configuration/producer/profile/SQL identities | Lifecycle evidence needs current producer | Full limiter/response/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown passes | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median48.346 ms, range45.787–49.239, sample SD1.638390; ratios unknown | Cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown passes | Full ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.394 ms, range10.921–11.703, sample SD0.289900; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup independent of source lane | Separate artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown passes | AOT startup and thresholds |

Dependency median18.433 ms, range17.690–18.771, sample SD0.463631; lowering median8.546 ms, range8.167–8.702, sample SD0.235044. Instrumented internal attribution only. Five rounds report variation; uncertainty intervals, full application-ready/first-response,throughput,p95,CPU,memory acceptance and Node ratios remain unknown. No causal speed claim or Node acquisition.

Owner selection now respects optional presence without new selectors, sentinels, exception adapters or owner resolvers. Metadata membership/body/type/relocation gates remain mandatory. Diagnostic hardening was removed before ordinary final checks and is not a product build mode.

Next repair linked relocation metadata publication: `CheckedLinkedProgramMetadata::add_relocation` separately inserts a duplicate-key set, a target map and an ordered record vector. An allocation failure after the first insertion can leave a ghost admitted key or incomplete target/record pair. This is confirmed source evidence, not yet an injected-failure reproduction. Compare a single lookup index plus prepared ordered record publication, define ownership/rollback invariants, and require OOM/retry/duplicate/membership tests before implementation acceptance. Full semantic portability, lifecycle/cancellation/GC/host-effect and all independent performance gates remain incomplete. The full goal stays active; Node comparisons stay disabled.


## Linked identity publication checkpoint (2026-10-15)

Current GA-produced binary SHA-256: `47b44d7964b5ced1c3d092060af04f5c795ff840ad514c1010dba6d807167d20`. Prior source/runtime/producer cohorts are historical. The previous goal turn was verified progress and matched the current baseline before edits. Evidence: `evidence/linked-identity-publication-20261014T183037Z/`, with two true red failures, corrected initial test flaw, exact source snapshots/diffs/hashes, design/research/review, current checks, five four-lane capture acquisitions, seven representative acquisitions and verified manifests.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Linked relocation metadata and bidirectional function binding | Five metadata and six binding allocation failures recover over empty/populated owners; ratios unknown | Two true red regressions, always-active Fast/Safe, C++ review; high confidence for tested boundaries | Three allocating relocation commits left ghost keys/inconsistent rows; second binding map could fail after forward publication | Remove duplicate key set; prepare geometric row capacity then strong map insertion/noalloc row; scalar iterator rollback on second index failure | Implemented and scoped verified | Removes one relocation key allocation/index; net performance unknown | OOM/retry/diagnostic/duplicates/prior-pointer/order/binding/freeze checks pass | Wider package failure/lifecycle matrix |
| Source and artifact linked runtime identity ownership | Canonical container addresses, lifetime and call membership pass; ratios unknown | Current unit owner/lifetime matrix, real imported product paths | Source cloned metadata and scanned relocation duplicates quadratically while artifact retained canonical metadata | One retained const metadata factory; remove copied catalogs, merge API and source/image construction selector | Implemented and scoped verified | Removes source metadata cloning/quadratic duplicate scan; net startup/CPU/memory unknown | Primary matrix and owned-call validation pass | Metadata immutability is current builder/publication contract; no new API-enforced seal |
| Real sharedCaptureOwner entry/factory identities | Five fresh acquisitions;1,500 asserted iterations per source/artifact/AOT-source/AOT-artifact execution lane; ratios unknown | Current producer, exact fixture/package identities and raw commands/oracle | Synthetic publication fixtures do not certify imported language behavior | Reacquire full unchanged nested/global/separate capture program | Reacquired | Unknown | All four distinct execution lanes pass | Full representative AOT Blog gate and wider semantic matrix |
| Current checked package invalidation fixture | Two source mutations reject stale packages; explicit v2 artifact immutable; ratios unknown | Current producer and retained source/artifact/log/trace acquisition | Package results require current runtime evidence | Reacquire ordinary invalidation | Reacquired | Unknown | Scoped invalidation passes | Complete artifact/invalidation matrix |
| Blog 1.0.0 ordinary source, five rounds | 325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Current producer/source/manifest/environment/SQL identities and full oracle | Unit metadata evidence alone does not establish backend behavior | Reacquire ordinary source path | Reacquired | Unknown | Status/body/headers/SQL/shutdown passes | Complete correctness and independent throughput,p95,CPU,memory |
| Same package, distinct configured GC window | 2049 validated:2048 successes+expected429;368020 native runs,2029 handoffs,four collection attempts; ratios unknown | Current configuration/producer/profile/SQL identities | Lifecycle evidence needs current producer | Full limiter/response/database oracle | Reacquired | Unknown | Scoped response/SQL/shutdown passes | Independent performance thresholds |
| Current source-cold, five rounds | Internal listener median46.716 ms, range45.300–47.883, sample SD0.994348; ratios unknown | Cache/adjacent artifacts disabled | Dependency/lowering remain startup attribution costs | Separate source acquisition | Reacquired | Unknown | Scoped health/schema/headers/shutdown passes | Full application-ready/first-response acceptance |
| Fresh checked artifact, five rounds | Internal listener median11.391 ms, range10.787–11.500, sample SD0.295381; ratios unknown | Current GA producer and fresh artifact hash | Artifact startup independent of source lane | Separate artifact acquisition | Reacquired | Unknown | Scoped artifact health/shutdown passes | Optional AOT startup and thresholds |

Dependency median18.120 ms, range17.564–18.351, sample SD0.317022; lowering median8.157 ms, range8.015–8.301, sample SD0.102241. Instrumented internal attribution only; five rounds report variation. Uncertainty intervals, full application-ready/first-response,throughput,p95,CPU,memory acceptance and all Node ratios remain unknown. Source facts about removed copies/allocations do not establish causal measured speed or memory benefit.

The metadata key set is gone. Ordered row growth is geometric, preparation may change capacity only, and publication completes without allocation after one strong map insert. Failed reverse binding erases only the newly inserted forward iterator and rethrows. Linked source/artifact runtime views now share one metadata object; the old copied metadata fields, merging API and construction selector are retired. Local calls require checked caller/target membership. Runtime binding remains single-owner before freeze; metadata is immutable after publication by contract, not a newly enforced seal. No compatibility owner or duplicate runtime was introduced.

Next close the explicit representative AOT gap using the actual VJ Blog checked-program package and complete HTTP/database/background-work/shutdown oracle. Current small capture AOT success does not certify the full application or unentered bodies materialized by whole-program publication. First acquire this ordinary optional package mode, preserve any failure and attribute its owning root before implementation. Do not narrow the workload to make AOT pass. Complete replacement correctness, lifecycle/cancellation/GC/host effects, semantic portability and all independent metric gates remain incomplete. The full goal stays active and Node comparisons stay disabled.

## Full Blog optional AOT checkpoint (2026-10-15)

Producer remains `47b44d7964b5ced1c3d092060af04f5c795ff840ad514c1010dba6d807167d20`.
No compiler/runtime/application change or new product selector was needed in this
cohort. Evidence: `evidence/vjblog-aot-20261014T185102Z/`. API, migration, worker and
host-effect packages were independently built through ordinary `--emit program
--aot`; source/package/runtime/environment identities and products are retained.
This is verified progress, not full replacement acceptance.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Full Blog 1.0.0 API AOT checked package, final rounds 6–10 | 325 validated responses; each 7476 native runs and 47 handoffs; ratios unknown | Package hash, exact commands/env, full health/posts status/body/header oracle, SQL logical digest, AOT/native-image trace; high for covered routes | Prior narrow AOT fixture did not certify the complete Blog package | Build complete existing API and run explicit checked package; preserve fallback and ordinary route behavior | Reacquired; acquisition scripts reviewed | Unknown | Five independent read-only databases/response oracles and SIGTERM exit0 pass | Full route-by-route archived mutation oracle, wider semantic/GC/lifecycle matrix and independent metrics |
| Same AOT API and AOT migration, existing real JWT HTTP integration | JWT forgery/injection/origin/replay rejection, authenticated CRUD, CORS and production HTTPS cases pass; ratios unknown | Existing full application script plus retained runtime tree and independent SQL integrity/delete/settings audit; scope-limited confidence | Existing integration overwrites per-response files and ignores shutdown exit status | Keep existing functional gate separate from quantitative response count; separately assert API/worker shutdown | Reacquired and SQL audited | Unknown | Script passes; persisted settings/deleted entities/integrity pass | Full per-response archive/headers and transient SQL effect oracle; requests excluded from 325 count |
| Actual Blog AOT worker/migration packages | Due post becomes published; active timer loop receives SIGTERM and exits0; ratios unknown | Reviewed bounded acquisition, package/env hashes, raw output, retained DB integrity | API requests alone do not prove background publication/cancellation | Run actual worker loop and observe SQL before shutdown | Reacquired | Unknown | Publication and active-loop orderly shutdown pass | Direct callback/task cancellation matrix and concurrent failure coverage |
| Existing asynchronous host-effect contract, AOT checked package | PASS marker, removed probe and exit0; ratios unknown | Exact package/producer and retained runtime/output | Full backend evidence still needs filesystem/crypto contract execution | Use existing unchanged product contract in optional package mode | Reacquired | Unknown | Covered async host effects/resource release pass | Wider host effect/resource failure matrix |
| Optional AOT startup, five rounds | Internal listener median17.102ms, range15.973–17.145, sample SD0.627763; ratios unknown | Instrumented traces and individual values in summary.json | Artifact load median10.137ms; digest median4.203ms; AOT activation median2.704ms. Owning algorithmic root not yet established | Keep AOT separate from normal artifact/source startup; preserve integrity gates | Attribution acquired | Unknown | Scoped readiness/first valid health oracle passes; quantitative acceptance unknown | End-to-end ready/first response, uncertainty interval, throughput,p95,CPU,memory and Node thresholds |

Artifact load range9.544–10.169ms, sample SD0.324358; digest range4.009–4.227ms,
sample SD0.113430; AOT activation range2.461–2.716ms, sample SD0.127837. These
phases overlap; do not sum overlapping costs or infer causal speed benefits.
Uncertainty intervals and every full acceptance metric/Node ratio remain unknown.
No Node comparison was run. Existing source-cold/normal artifact evidence remains
in its own prior acquisition cohort with the same producer, not merged with AOT.

Acquisition review found optimized Python could erase assertions, non-closing
SQLite contexts, missing worker artifact identity and weak AOT activation proof.
These are corrected and final acquisitions were rerun; explicit optimized-Python
rejections are retained. Initial acquisitions and the incorrect `settings` table
audit failure remain historical acquisition evidence. The correct application
table is `site_settings`; no product failure was inferred from that harness error.

Next examine the measured artifact authentication/load cost and AOT activation
with exact package sizes and profiles before choosing a design. Preserve package
authentication and all-body checks; do not introduce a prepared/cache-only lane.
The full representative AOT package now has broader scoped correctness evidence,
but the complete replacement gate, every route's archived effect oracle, broader
cancellation/GC/semantic portability, and all independent performance gates are
still incomplete. The full goal remains active; Node comparisons stay disabled.


## Artifact storage attribution checkpoint (2026-10-15)

The previous goal turn was verified progress; its 188-file full Blog AOT evidence
manifest was reauthenticated. Producer remains
`47b44d7964b5ced1c3d092060af04f5c795ff840ad514c1010dba6d807167d20`.
Evidence: `evidence/artifact-section-bounds-20261014T190050Z/`. This investigation
changes the next design choice; it does not claim a product optimization.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Existing full Blog AOT package, unchanged hash | 13,618,254 bytes; owner records3,849,458; linked tables2,063,186; certificates1,707,800; execution3,609,024; native2,269,532; ratios unknown | Exact authenticated package/section parser and two owner records; high for byte dimensions | Canonical local owners and flattened execution records coexist; neither owner record equals flattened tables/facts/certificates | Preserve independently relinkable owners; do not delete this section or restore an old compact-index shortcut | Attribution complete; canonical physical-store design not implemented | Unknown | Structure acquisition passes | Verified local/linked rebase views and reconstruction before any format redesign |
| Same producer, malformed overflow-length package | Exit1 with controlled section-table rejection; ratios unknown | Retained mutated artifact/command/stdout/stderr | Suspected size-wrap failure was not reproduced under current limits | Retain negative result, do not change decoder based on suspicion | No product change | Unknown | Covered malformed file rejects | Wider hostile file/limit/platform matrix |
| Current macOS artifact acquisition, verified truncate/mutate boundary | Four combinations pass with expected digest present/absent; ratios unknown | Corrected always-active guarded Fast diagnostic, C++ review, verified flush/close/readback/zero file size | Mapped-input failure was not reproduced on this platform at this callback boundary | Do not implement a speculative loader replacement; preserve scoped evidence | Diagnostic retained in evidence; ordinary test/product sources restored exactly | Unknown | Original acquired path and executable result survive verified pathname mutation | Other platforms/timings; these passes prove neither portable mmap guarantees nor full manifest admission |

Two diagnostic compilation defects (helper declaration and const file owner) are
retained and corrected; they are test-authoring failures, not runtime defects.
Names beginning `red` are acquisition labels and do not establish a product red.
The preliminary stable-input design note remains unimplemented. Consulted mature
sources do not count as implemented research. Current performance evidence remains
in the previous unchanged producer cohorts; no new speed or memory claim and no
Node acquisition. All full acceptance metrics/Node ratios remain unknown.

Next trace physical owner/flattened sharing and the relinking boundary to define a
single canonical package representation that preserves independent composition,
type identity, relocations and full semantic admission. The current format's
required ownership semantics must survive its replacement. Do not use a compact
benchmark path or discard package owners simply to reduce authenticated bytes.
The complete correctness/performance goal remains active.


## Canonical type relocation checkpoint (2026-10-15)

The previous goal turn was verified progress: its storage/mutation experiments
changed the next design choice, and its 32-file manifest was authenticated. Current
final GA binary SHA-256: `277e92a321518e2b43d57bc68da945435e66ba84ebe0c9445a2cc00bebb8b96d`.
Earlier ordinary, diagnostic and pre-GA producer cohorts are historical. Evidence:
`evidence/canonical-type-relocation-20261014T191151Z/`, with diagnostic counts,
preimplementation design, source snapshots/diff, reviews, guarded checks, current
package identities and fresh acquisitions. A producer preflight rejected a stale
pre-GA identity before acquisitions; final producer inputs were reauthenticated.

| Workload/package identity | Current values and Node ratios | Evidence/confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Ordinary full Blog source package, diagnostic attribution | 7,362 relocation queries and 510,619 node probes; 65 fully validated responses; ratios unknown | Actual product path, temporary counter source/binary, HTTP/SQL/shutdown oracle; high for counted work, no timing causation | Linker repeatedly scanned every canonical graph node to recover a word whose representative index was already encoded | Existing graph owns validated canonical-node inversion; no reverse cache | Implemented in shared table/certificate relocation; counters removed | Eliminates graph-length traversal per identity; net startup/CPU/memory unknown | Old-scan equivalence, aliases/cycles/copies/merge invalidation, zero/extreme/unknown and budget-zero/noexcept checks pass in Fast/Safe | Full identity/package portability and physical store redesign |
| Current checked graph/linker owner | Canonical fixed-point and bounded remap query; ratios unknown | C++ review, corrected complete nominal fixture, current guarded suites and diff hygiene | New index/cache would duplicate canonical facts and become stale across host merge | Validate word-1 against current representative fixed point, then destination identity | Implemented and scoped verified | Constant bounded query with no allocation/extra owner | Source/destination bounds, absent-zero behavior and existing semantic admission retained | Full language/package matrix |
| Real sharedCaptureOwner package and current artifacts | Five rounds per source/artifact/AOT-source/AOT-artifact; 1,500 loops and 7,500 checked call results per execution lane; ratios unknown | Retained full fixtures/artifacts, exact marker and before/after identity checks | Unit reverse lookup does not prove imported capture semantics | Reacquire unchanged full fixture through ordinary product commands | Reacquired | Unknown | All four execution lanes pass | Wider representative semantics and tier acceptance |
| Current final producer owner/compiler/invalidation contracts | Current owner/compiler checks and two-mutation invalidation pass; ratios unknown | Final-binary checks, retained script output; Blog GA also passes in its recorded producer acquisition | GA producer generation changed after initial build | Authenticate final generation and rebuild packages | Reacquired; stale preflight retained | Unknown | Current scope passes | Full artifact invalidation/composition matrix |
| Blog 1.0.0 ordinary source, final rounds 1–5 | 325 validated responses; each 8,952 native runs and 47 handoffs; ratios unknown | Exact application and engine/installed stdlib bytes, full response/SQL/shutdown oracle | Type relocation is on ordinary linking boundary | Keep full unchanged API/data and normal tier policy | Reacquired | Unknown | Covered responses, database digest and SIGTERM exit 0 pass | Complete route/effect matrix and independent throughput/p95/CPU/memory |
| Fresh normal checked Blog package, final rounds 6–10 | 325 validated responses; each 8,952 native runs and 47 handoffs; ratios unknown | Fresh current-producer package, exclusive artifact mode and complete oracle | Native image is optional in normal checked publication | Authenticate artifact mode independently from AOT; preserve native promotion after load | Reacquired | Unknown | Covered response/SQL/shutdown/native/fallback checks pass | Complete package/tier and performance matrix |
| Fresh AOT Blog package, final rounds 1–5 | 325 validated responses; each 7,476 native runs and 47 handoffs; ratios unknown | Fresh package, exclusive AOT activation/native-image decode trace, full oracle | Optional package mode needs current all-body/native admission evidence | Full API/package unchanged; same shared runtime | Reacquired | Unknown | Covered response/SQL/shutdown pass; existing AOT JWT HTTP and independent post-run SQL audit also pass | Archived transient CRUD effect oracle, wider AOT semantics and metric thresholds |
| Actual current AOT worker/migration packages | Scheduled post publishes; active timer loop SIGTERM exits 0; DB integrity passes; ratios unknown | Exact packages/env, bounded worker acquisition and retained DB/output | Read-only API probes do not establish background work | Actual unchanged worker package and timer loop | Reacquired | Unknown | Publication and scoped orderly shutdown pass | Broader task/callback cancellation and host-effect failure matrix |
| Source-cold startup, five rounds | Internal listener median 42.246ms, range 41.977–43.263, sample SD 0.581897; ratios unknown | Adjacent/cache disabled; individual instrumented traces | Dependency admission and lowering remain independent attribution costs | Keep source lane separate | Reacquired | Unknown | Scoped readiness/first health/body/headers/SQL/shutdown pass | Full ready/first-response, uncertainty and thresholds |
| Normal artifact startup, five rounds | Internal listener median 11.336ms, range 11.252–12.114, sample SD 0.362278; ratios unknown | Fresh non-AOT package and separate traces | Artifact load/authentication cost remains | Separate normal artifact acquisition | Reacquired | Unknown | Scoped startup correctness pass | Independent quantitative startup/CPU/memory acceptance |
| Optional AOT startup, five rounds | Internal listener median 16.123ms, range 15.985–16.252, sample SD 0.124107; ratios unknown | Fresh AOT package and separate activation trace | AOT load/activation remains distinct from normal artifact | Separate optional package acquisition | Reacquired | Unknown | Scoped AOT startup correctness pass | Full readiness/uncertainty/thresholds |

Source dependency median 15.208ms, range 14.788–15.240, sample SD 0.190470;
lowering median 7.812ms, range 7.663–8.177, sample SD 0.196613. Normal artifact load
median 6.112ms, range 6.074–6.402, SD 0.135601; digest median 2.303ms, range
2.288–2.384, SD 0.039753. AOT load median 9.622ms, range 9.600–9.839, SD 0.098733;
digest median 4.027ms, range 4.008–4.104, SD 0.038577; activation median 2.500ms,
range 2.442–2.553, SD 0.046414. Instrumented internal attribution only; phases may
overlap. Individual values are retained. Uncertainty intervals, full application-
ready/first-response, throughput,p95,CPU,memory and all Node ratios remain unknown.
Removed probes do not establish a causal measured speed/memory benefit across
historical producer/configuration cohorts. No Node comparisons were acquired.

Initial fixture provenance and normal-artifact native-image oracle failures are
retained as test/acquisition defects. Source and artifact/AOT phase authentication,
strict boolean health fields, selected stdlib identity, mode/round path validation,
bounded subprocess cleanup and accurate capture totals were corrected in review.
The failed ordinary-artifact acquisition is excluded from the final 325 count.
The existing JWT script does not archive every complete response or assert server
exit status; its requests remain excluded from quantitative counts. Worker evidence
is active-loop SIGTERM shutdown, not direct observation of all callback outcomes.

The graph's canonical representative is now the one authority for identity
inversion; no new cache, selector, adapter or runtime was introduced. Independent
local package owner data is still preserved. Next define and implement canonical
physical owner/body storage and relocation views, retaining fresh multi-package
closure composition and type/nominal/relocation proofs before retiring copied
catalogs. Complete replacement correctness, portability, lifecycle/GC/cancellation
and every independent performance gate remain incomplete. The full goal stays
active; Node comparisons remain disabled.


## Single runtime closure resolver — 2026-10-15

Current ordinary producer SHA-256: `7544118d7abcf518a6472b2e0fa84a082364dda6a438ff294f7194ea1ee836a1`. Evidence: `docs/plan/evidence/single-closure-resolver-20261014T193704Z`.
The preceding type-relocation cohort and diagnostic source round 1 are historical
for this runtime change. Final source rounds are 2–6; artifact and AOT rounds 1–5.

The real Blog baseline allocated an extra closure catalog with 2 units, 470
function rows and 31 call rows, plus a separate component index of 470 functions.
The published linked program already owned authenticated function slots and
metadata relocation targets. The replacement deletes `CheckedPackageClosure`,
its result types, and the component's duplicate function index. Direct, lazy and
checked deferred-external calls use the existing canonical slot/metadata lookup.
Local package owners and their independent type/signature domains are retained.
Publication checks were moved to the owning boundary before deletion.

The preimplementation design compared one lookup authority with retaining another
cache, using [LLVM ORC's symbol ownership design](https://llvm.org/docs/ORCv2.html).
No LLVM API or backend was added. Boundaries, lifetimes, failure behavior, fallback
and migration checks are recorded in
`docs/design/vj-single-closure-resolver-2026-10-15.md`.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Blog 1.0.0 duplicate resolver | 2 unit/470 function/31 call rows plus 470 component index entries; ratios unknown | Diagnostic source/counts and final diff; high structural confidence | Three overlapping runtime lookup authorities | One canonical linked identity/relocation index | Duplicate owner and maps removed | Fewer allocations and lookup ownership; time/RAM magnitude unknown | C++ review and Fast/Safe pass | Physical owner/body serialization still duplicated |
| Projected primary-package owners | Nine cases; ratios unknown | Final Fast/Safe test logs and retained-pointer assertions | Local signature words and canonical slots have distinct domains | Validate metadata at publication, preserve local owners | Implemented | Correctness, no quantified speed claim | Invalid signatures/async and unknown identities rejected; no-allocation lookup passes | Projection tests do not prove complete syntax/manifest parity |
| Real two-module shared captures | Five rounds per four lanes; 7,500 checked results per lane; ratios unknown | Exact sources, fresh artifacts, output oracle | Replacing lookup must preserve shared mutable captures | Same checked package contract across source/artifact/AOT-source/AOT-artifact | Reacquired | Unknown | All four lanes pass | Wider closure/ownership/failure matrix |
| Product/compiler/middleware/Blog GA | All scoped checks pass; ratios unknown | Final producer check logs and GA log | Retirement must not revive alternate owners | Keep ordinary product ownership | Verified | Unknown | Owner/compiler/middleware/GA and package invalidation pass | Complete replacement correctness gate |
| Blog ordinary source rounds 2–6 | 325 validated responses; each 8,952 native runs/47 handoffs; ratios unknown | Full response, header, SQL and SIGTERM oracle | Source admission/lowering costs remain | Source-cold remains separate | Reacquired | Unknown | Database unchanged; exit 0 | Complete effects/routes and independent quantitative metrics |
| Blog normal artifact rounds 1–5 | 325 validated responses; each 8,952 native runs/47 handoffs; ratios unknown | Fresh package/current producer/trace authentication | Normal package load remains distinct | Preserve optional native promotion | Reacquired | Unknown | Full covered response/SQL/shutdown oracle passes | Complete tier/artifact/fallback matrix |
| Blog optional AOT rounds 1–5 | 325 validated responses; each 7,476 native runs/47 handoffs; ratios unknown | Fresh package/AOT activation/native-image traces | AOT activation has separate admission boundary | Same shared runtime | Reacquired | Unknown | Covered HTTP/SQL/shutdown and AOT JWT pass | JWT script is excluded from quantitative response counts |
| Current AOT migration/worker | Scheduled post published; active-loop SIGTERM exit 0; ratios unknown | Retained DB/output/env/package identities | HTTP read probes do not prove background effects | Exercise actual timer worker | Reacquired | Unknown | Publication and DB integrity pass | Broader callback cancellation/failure matrix |
| Instrumented internal listener startup, five rounds each | Source median 42.355ms; artifact 11.710ms; AOT 16.925ms; ratios unknown | Individual traces/summary, scoped attribution confidence | Admission, load and activation are separate | Keep modes and generations separate | Reacquired | Unknown | Scoped startup correctness passes | Full application-ready/first-response, uncertainty and thresholds unknown |

source: internal listener values [42.225, 42.533, 42.355, 43.478, 42.164] ms; range 42.164–43.478 ms; sample SD 0.537148 ms.

artifact: internal listener values [11.351, 11.948, 11.348, 12.06, 11.71] ms; range 11.348–12.060 ms; sample SD 0.329974 ms.

aot: internal listener values [16.247, 17.201, 16.925, 16.306, 17.142] ms; range 16.247–17.201 ms; sample SD 0.457391 ms.

These are instrumented internal attribution values, not accepted application-ready
or first-response timings. Phases may overlap. Uncertainty intervals, throughput,
p95, CPU per validated response, memory and every Node ratio remain unknown.
Deleting duplicate catalogs does not establish a causal measured time/RAM benefit.
No Node comparison was acquired.

The existing JWT script validates real authentication, replay, settings and
production policies but does not archive every complete response or assert server
exit status; its requests are excluded from response totals. The retained post-run
SQL audit confirms deleted post/page/category fixtures, persisted site title and
database integrity. Worker evidence observes active-loop SIGTERM shutdown, not
every callback cancellation outcome.

Full replacement acceptance remains incomplete. The next ownership boundary is
canonical physical package/body storage with local relocation views; independent
package relinking and local type identities must pass before retiring copied
owner data. The goal stays active and Node comparisons stay disabled.


## Required owner admission and canonical source roots — 2026-10-15

Current ordinary producer SHA-256: `b659e77618d8ef4b9c7a88f3eafe9f951d960ca2924292eb6f488e22e135a77b`. Evidence: `docs/plan/evidence/owner-section-boundary-20261014T195943Z`. Previous resolver cohort is historical after this runtime/publication change.

Physical storage inspection confirmed current normal Blog package 7,786,882 bytes
and AOT 13,618,254 bytes, each retaining a 3,849,458-byte independent owner section
with two owners. The section remains separate from flattened linked tables and
certificates. This is measured wire size, not resident-memory attribution. Physical
storage convergence is incomplete; direct wire aliasing has not been proved.

Before redesigning that boundary, a re-signed structural negative exposed a real
acceptance gap: v13 accepted a zero-byte required owner section; short sections
could reach magic reads without a prefix bound. The decoder now rejects owner
sections shorter than eight bytes before certificate decoding, for both ordinary
identity restoration and full independent owner restoration.

Positive independent-owner controls exposed a second boundary mismatch. Source
admission accepts absent annotation roots and derives checked local facts; strict
image admission requires dense roots. The reported value_roots=0/3 referred to raw
tables, not stale Function certificates. Source publication now seals absent roots
from final checked transfer facts after all rewrites/admission, preserves explicit
anchors and skips unmaterialized lazy declarations. Failed dimensions/allocation
publish no source owner. Image validation remains strict and does not repair roots.
Owner encoding also uses one complete-table certificate/transfer admission path;
the lowering-context/publication-certificate selection and fallback were retired.

Design, research comparison, boundaries, lifetime/concurrency, failures, migration
and checks were recorded before each implementation change in
`docs/design/vj-required-owner-section-admission-2026-10-15.md`. The container
comparison references [LLVM's bitcode wrapper format](https://llvm.org/docs/BitCodeFormat.html#bitcode-wrapper-format); it motivated VJ's bounded section admission, not a new backend.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| v13 normal/AOT checked artifact owner prefix | 32 re-signed short sections + four zero-count sections; ratios unknown | Red/green Fast/Safe and exact test source; high correctness confidence | Envelope digest does not imply nested section completeness | Require complete mandatory prefix before reads/decode | Implemented | Correct structural rejection; performance unknown | All36 negatives rejected; four valid restored executions pass | Broader malformed artifact arithmetic/record matrix |
| Source/local owner checked roots | Source counter and four restored sessions return101 including initialization; ratios unknown | Root-dimension assertions and source-equivalent result oracle | Absent source annotation roots conflict with strict dense image roots | Seal absent roots from final inferred local facts transactionally | Implemented and reviewed | One source/image table contract; time/RAM effect unknown | Fast/Safe complete suites pass; explicit anchors retained in implementation | Broader ownership/type/nominal and allocation-failure acceptance |
| Owner artifact certificates | One exact-table admission path; ratios unknown | Before/after diff and full-owner positive controls | Multiple proof selection paths obscure encoded-generation invariants | Fresh complete local-table proof, no selector/fallback | Implemented | Maintainability/correctness; encoder cost unknown | Full owner restore and current real package gates pass | Canonical physical body/owner serialization |
| Real two-module captures, four lanes | Five rounds; 7,500 checked results per lane; ratios unknown | Exact source/product/artifacts and output oracle | Lookup/storage migration must retain captured state and relinking | Source/artifact/AOT-source/AOT-artifact share package contract | Reacquired | Unknown | All four lanes pass | Wider capture/cancellation/host-effect matrix |
| Ordinary product/compiler/middleware/Blog GA and package invalidation | All scoped checks pass; ratios unknown | Current-producer bounded logs | Product must use checked owner and reject changed packages | Ordinary product only | Reacquired | Unknown | All scoped gates pass | Complete replacement correctness remains unproved |
| Blog 1.0.0 source, fresh rounds1–5 | 325 validated responses; native runs per round [8952, 8952, 8952, 8952, 8952]; handoffs [47, 47, 47, 47, 47]; ratios unknown | Exact app/engine/installed stdlib and fresh package identities, response/header/SQL/SIGTERM oracle | Mode-specific admission/load/activation boundary | Separate source-cold, normal artifact and AOT | Reacquired | Unknown | Covered HTTP, unchanged DB and SIGTERM exit0 pass | Complete route/effect matrix and independent metric acceptance |
| Blog 1.0.0 artifact, fresh rounds1–5 | 325 validated responses; native runs per round [8952, 8952, 8952, 8952, 8952]; handoffs [47, 47, 47, 47, 47]; ratios unknown | Exact app/engine/installed stdlib and fresh package identities, response/header/SQL/SIGTERM oracle | Mode-specific admission/load/activation boundary | Separate source-cold, normal artifact and AOT | Reacquired | Unknown | Covered HTTP, unchanged DB and SIGTERM exit0 pass | Complete route/effect matrix and independent metric acceptance |
| Blog 1.0.0 aot, fresh rounds1–5 | 325 validated responses; native runs per round [7476, 7476, 7476, 7476, 7476]; handoffs [47, 47, 47, 47, 47]; ratios unknown | Exact app/engine/installed stdlib and fresh package identities, response/header/SQL/SIGTERM oracle | Mode-specific admission/load/activation boundary | Separate source-cold, normal artifact and AOT | Reacquired | Unknown | Covered HTTP, unchanged DB and SIGTERM exit0 pass | Complete route/effect matrix and independent metric acceptance |
| Fresh AOT migration/worker and JWT HTTP | Scheduled publication, active-loop SIGTERM exit0, DB integrity and retained post-run JWT SQL audit pass; ratios unknown | Retained packages/env/output/DB | Read-only response probes do not cover auth mutation/background work | Actual unchanged worker and JWT listener paths | Reacquired | Unknown | Scoped auth/replay/settings/production-policy and worker gates pass | JWT script excludes quantitative counts; wider callback cancellation/failure matrix |

source internal listener values: [70.52, 48.326, 46.265, 47.023, 45.726] ms; median 47.023, range 45.726–70.520, sample SD 10.637159 ms.

artifact internal listener values: [12.162, 12.135, 13.996, 12.52, 12.457] ms; median 12.457, range 12.135–13.996, sample SD 0.769603 ms.

aot internal listener values: [17.877, 18.3, 17.995, 18.057, 17.613] ms; median 17.995, range 17.613–18.300, sample SD 0.251585 ms.

Retain the first source round70.520ms and its variation; do not discard it or
replace it with a warmed acquisition. Individual phase values are in summary.json
and raw traces. These instrumented internal listener values do not establish full
application-ready/first-response times or a causal improvement/regression across
producer generations. Uncertainty intervals, throughput, p95, CPU per validated
response, memory and every Node ratio/threshold remain unknown. No Node comparison
was run. Package byte sizes remain unchanged for this real Blog workload.

The first attempted certificate-only fix still failed; its failure is retained.
Test compile/oracle defects and all corrective steps are classified separately
from product defects in failure-classification.json. C++ review has no unresolved
findings; unavailable clang-tidy/cppcheck are not claimed as executed. Acquisition
helpers were copied unchanged from the preceding reviewed cohort.

Next define physical package/body canonical storage and package-local relocation
views against the measured wire duplication. Preserve independent owner/relink
proofs before retirement. Complete five-tier, GC/lifecycle/cancellation/host-effect
and all independent performance acceptance remain incomplete. Goal stays active.


## Canonical checked body transport — 2026-10-15

Final ordinary producer SHA-256: `ae64b467ec5850a5c757cb2dccedc2439c88e5616ab44c3223f6d466f26a6acb`. Evidence:
`docs/plan/evidence/canonical-body-transport-20261014T201717Z/final-acquisition`. Parent-directory acquisitions before final cleanup are
historical, as is the preceding owner-section v13 cohort. All final lanes use
fresh v14 packages, current installed stdlib, unchanged application and dataset.

The confirmed wire root cause was FNC1 serializing another complete instruction,
block, parameter and capture stream beside checked tables, both linked and local.
The v14 contract removes that transport and its codec entirely. Source and image
publication construct functions from the same canonical checked CFG through
structural, capture and program-body admission; persisted checked type facts
avoid repeating graph inference. Host, aggregate/layout and type-completeness
checks remain. Dense image roots and complete bodies are required before source
sealing can repair anything. Independent local tables retain local graph identities
and generation digests, enabling genuine relinking into a different closure.

The former source-only artifact encoder, old versions1–13 decoder branches, old
owner formats, separate frame transport and unused EXI block-format selector are
retired. Only v14/VPO4 is accepted. The section directory's function/frame slots
and local record's former function length are reserved zero; nonzero is rejected.
Semantic interface schema13 is separate from execution format14; its aggregate
reader now accepts execution14 only. No compatibility adapter or alternate runtime
was introduced.

The preimplementation design compared keeping/compressing duplicate certificates
with canonical code plus verification facts, using the [JVM Code and StackMapTable
contract](https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-4.html#jvms-4.7.3).
Boundary, invariants, lifetimes, concurrency, failures, migration, tradeoffs and
checks are recorded in `docs/design/vj-canonical-checked-body-transport-2026-10-15.md`.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Blog1.0.0 ordinary checked v14 package | 7,786,882→4,371,610 bytes; 3,415,272 removed; Node ratios unknown | Retained old/new packages, exact section sizes and SHA256; high wire confidence | Full FNC bodies duplicated linked and local CFG | Retire FNC1 transport; canonical tables + type facts | Implemented | Exact wire reduction; runtime time/RAM effect unknown | Reserved function slots zero; all local generation digests verify | Physical local/linked table duplication and runtime body copies remain |
| Blog1.0.0 optional AOT v14 package | 13,618,254→10,202,814 bytes; 3,415,440 removed; ratios unknown | Fresh AOT package, section hashes and native activation trace | Optimized linked certificate plus local certificate duplicate bodies | Same v14 contract; AOT tier policy unchanged | Implemented | Exact wire reduction; startup/CPU effect unknown | AOT/native-image authentication and all covered HTTP/SQL gates pass | Complete AOT semantics and all metric thresholds |
| v14 envelope/owners/canonical roots | 120 re-signed negative cases and four restored executions equal source101; ratios unknown | Final Fast/Safe source+logs and read-only C++ review | Retired format/reserved lengths/root repair must not bypass one body authority | Strict structural/dense-root admission, no legacy fallback | Implemented and reviewed | Correctness/repair clarity; speed unknown | All active product suite checks pass | Broader adversarial artifact and semantic/type matrix |
| Current product/compiler/middleware/stdlib/GA | All scoped gates pass; ratios unknown | Final bounded logs, installed package identities | Semantic aggregate reader initially capped old execution versions | Migrate owning predicate, retain separate semantic schema | Verified | One current wire authority | Ordinary build, GA, product/compiler/middleware and invalidation pass | Complete replacement correctness and portability |
| Real shared capture source/artifact/AOT-source/AOT-artifact | Five rounds each; 7,500 checked results per lane; ratios unknown | Exact source/product/fresh package/output oracle | Body transport retirement must preserve captures and local relinking | Same checked package/runtime model | Reacquired | Unknown | All four lanes pass | Broader ownership, concurrent lifecycle and failure matrix |
| Blog1.0.0 final source, rounds1–5 | 325 validated responses; each 8952 native runs and 47 handoffs; ratios unknown | Full status/body/header/SQL/shutdown oracle, exact app/engine/installed stdlib bytes | Source admission vs image reconstruction vs optional AOT activation | Keep lanes and generations separate | Reacquired | Unknown | Covered response/DB/SIGTERM exit0 checks pass | Complete effects/routes and independent quantitative acceptance |
| Blog1.0.0 final artifact, rounds1–5 | 325 validated responses; each 8952 native runs and 47 handoffs; ratios unknown | Full status/body/header/SQL/shutdown oracle, exact app/engine/installed stdlib bytes | Source admission vs image reconstruction vs optional AOT activation | Keep lanes and generations separate | Reacquired | Unknown | Covered response/DB/SIGTERM exit0 checks pass | Complete effects/routes and independent quantitative acceptance |
| Blog1.0.0 final aot, rounds1–5 | 325 validated responses; each 7476 native runs and 47 handoffs; ratios unknown | Full status/body/header/SQL/shutdown oracle, exact app/engine/installed stdlib bytes | Source admission vs image reconstruction vs optional AOT activation | Keep lanes and generations separate | Reacquired | Unknown | Covered response/DB/SIGTERM exit0 checks pass | Complete effects/routes and independent quantitative acceptance |
| Actual current AOT migration/worker and JWT API | Scheduled publish, active-loop SIGTERM exit0 and DB integrity pass; JWT auth/replay/settings/production policy and post-run SQL audit pass; ratios unknown | Retained package/env/output/DB and bounded acquisitions | Read-only HTTP does not prove mutation/background work | Actual product worker/listener paths | Reacquired | Unknown | Scoped effects and shutdown pass | JWT requests excluded from quantitative totals; broader callback cancellation/host-effect failures |

source internal listener values [42.088, 45.691, 47.332, 46.263, 46.862] ms; median 46.263, range 42.088–47.332, sample SD 2.083466 ms.

artifact internal listener values [14.137, 13.57, 13.349, 13.922, 13.899] ms; median 13.899, range 13.349–14.137, sample SD 0.312861 ms.

aot internal listener values [18.99, 19.06, 18.735, 18.561, 19.229] ms; median 18.990, range 18.561–19.229, sample SD 0.265971 ms.

Baseline FNC decode median was0.842ms for normal and0.863ms for AOT. The
final transport phase is absent, but canonical body construction and verification
now execute during image admission. One normal round records functions3.701ms,
with470 copy/validate events totaling0.932ms and470 dominance/borrow events
totaling0.630ms; initial admission totals4.840ms. Parent/child phases overlap and
unattributed time includes other work and diagnostic callbacks. These do not
establish a causal speed benefit, regression magnitude, or end-to-end CPU cost.
Individual per-round phase values are retained in summary and raw traces.

All timings are instrumented internal attribution. Full application-ready and
first valid response elapsed time, throughput, p95, CPU per validated response,
resident memory, uncertainty intervals and every Node ratio/threshold remain
unknown. No Node comparison was acquired. Smaller packages do not establish
faster startup. Source-cold, artifact and AOT remain independent lanes.

The first ordinary build failed because the semantic aggregate reader did not
yet accept execution14; failure and owning repair are retained. Review's image
root strictness issue was resolved with explicit admission and re-signed tests.
The historical `tests/ir/test_cpp_checked_type_graph.cpp` source-only transport
cases were migrated to component publication, but no current build registration
was found for the whole standalone harness, so its execution is not claimed.
Active C++ product/type-graph checks inside Fast/Safe and compiler-owned real
source/artifact gates are separate evidence. Full historical-harness coverage
remains a verification gap, not a completed check or an active retired queue.

Acquisition helpers are unchanged reviewed copies. JWT shell integration does
not retain every complete response or assert server exit status; its requests
are excluded from quantitative response totals. Post-run retained DB audit checks
deleted fixtures, persisted title and integrity. Worker evidence observes active
timer-loop SIGTERM shutdown, not all callback cancellation outcomes.

Next converge runtime body storage and independent local/linked table relocation
views using measured admission/copy costs. Do not restore a second wire body,
cache/selector or compiler/runtime authority to reduce load cost. Complete
five-tier, semantic package, GC/lifecycle/cancellation/host-effect, portability
and every independent performance acceptance remain incomplete. Goal stays active.

## Canonical CFG topology and failure dominance — 2026-10-15

Evidence: `docs/plan/evidence/canonical-cfg-topology-20261014T205305Z`.
Final ordinary producer SHA-256: `b509fc10cb34c376641f2401cf0f2c8b6b50e12f5bf02f0a9680871cbad4f0d9`. The previous
body-transport cohort is historical after this runtime change. Its baseline
binary and source snapshots are retained; source-round-1 here is a diagnostic
acquisition only, excluded from final timing and response totals. Final source
rounds2–6, artifact1–5 and AOT1–5 use the final producer and freshly built v14
packages, with identical application, dataset, engine and installed stdlib bytes.

The real Blog diagnostic counted327 admission predecessor constructions and327
dominance constructions over the same789 block rows/558 predecessor edges.
PHI admission and LT dominance now share one transient validated topology. Root
liveness uses the same constructor on its pinned raw body. Dense unique IDs,
validated entry/targets, source storage positions, ordered deduplicated successors
and sorted unique CSR predecessor rows replace the overlapping edge authorities.
PHI uniqueness uses transient dense marks instead of per-block hash sets. No
permanent cache, runtime owner, compatibility path or selector was added.

The preimplementation design compares hash sets, a cache and one validated
structural snapshot using LLVM GraphTraits and Go SSA edge invariants. VJ keeps
one PHI input per predecessor block; Go's parallel edge identity is deliberately
not copied. Boundaries, ownership, lifetimes, concurrency, errors, migration and
checks: `docs/design/vj-canonical-cfg-topology-2026-10-15.md`.

A separate owning-boundary defect was reproduced in raw product admission:
a diamond's Failure operand defined on only one arm was wrongly accepted.
The red test abort and exact command are retained. Failure now receives the same
dominance check as other consumed terminator values; the diamond rejects and
the same constant defined at entry accepts. Structural scalar/type rules and
unreachable-body policy are unchanged. C++ review found no issues in topology or
the incremental fix. clang-tidy/cppcheck were unavailable on PATH, not claimed.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Blog1.0.0 ordinary source diagnostic |327+327 constructions, each789 blocks/558 edges; ratios unknown | Removed diagnostic counters,65 fully validated responses, SQL digest and SIGTERM0; high structural confidence | PHI and dominance independently reconstructed identical control edges | One transient topology shared during admission; common root-map constructor | Implemented; diagnostic marker absent from final binary | One overlapping construction retired; time/CPU/RAM improvement unknown | Active oracle and representative gates pass | Physical body copies and independent local/linked table storage remain |
| CFG and GC structural checks |6,174 independent graph/dominance oracle comparisons plus invalid/stale/parallel/suspend/PHI/OOM/permutation/root cases; ratios unknown | Active Fast/Safe product and GC logs, scoped C++ review | Multiple edge authorities could disagree on invalid IDs and duplicate targets | Dense validated CSR topology with original storage positions | Implemented and verified | Correctness and lower allocation complexity; speed unknown | Product and GC Fast/Safe pass | Broader graph sizes, platforms and full replacement gate |
| Failure terminator admission | Diamond rejected; entry-defined positive accepted; ratios unknown | failure-dominance-red/green logs and Safe test; high reproduced correctness confidence | Failure's scalar validity checked but defining block did not have to dominate use | Check all reachable Failure operands at SSA dominance boundary | Implemented and reviewed | Prevent uninitialized SSA read; speed unknown | Negative and positive raw admission cases pass | Broader adversarial semantic package matrix |
| Product/compiler/middleware/invalidation/GA | All scoped gates pass; ratios unknown | Current producer, bounded commands and logs | Shared topology must preserve current product contracts | Same ordinary product paths and v14 package contracts | Reacquired | Unknown | All covered checks pass | Complete semantics, portability and release acceptance |
| Blog1.0.0 final source rounds2–6 |325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Exact app/stdlib/dataset/product identities and full response/SQL/exit0 evidence | Source admission distinct from checked artifact reconstruction | Keep source lane independent | Reacquired | Unknown | All covered responses and shutdown pass | Full application-ready, latency/throughput/CPU/RAM acceptance unknown |
| Blog1.0.0 final artifact rounds1–5 |325 validated responses; each8952 native runs/47 handoffs; package4,371,610 bytes; ratios unknown | Fresh checked v14 package and current product identities | Checked image admission distinct from source and AOT | Same canonical graph and runtime contract | Reacquired | Unknown | All covered responses and shutdown pass | Independent artifact startup and steady-state acceptance unknown |
| Blog1.0.0 final AOT rounds1–5 |325 validated responses; each7476 native runs/47 handoffs; package10,202,814 bytes; ratios unknown | Current v14 AOT native-image authentication and activation traces | Optional native tier activation distinct from other startup modes | Same checked package/runtime model | Reacquired | Unknown | All covered responses and shutdown pass | Full AOT semantics and independent thresholds unknown |
| Shared capture source/artifact/AOT-source/AOT-artifact | Five rounds each;7,500 checked call results per lane; ratios unknown | Fresh packages and exact output oracle | Graph/root changes must retain heap/capture and fallback semantics | Existing ordinary multi-package runtime contract | Reacquired | Unknown | All four lanes pass | Broader concurrent ownership/lifecycle/failure matrix |
| AOT worker and JWT HTTP/SQL | Scheduled publication, active timer-loop SIGTERM0, DB integrity and JWT mutations/policies pass; ratios unknown | Retained AOT packages, .env, logs, DB and post-run SQL audit | Read-only requests do not validate background work and mutations | Actual product listener/worker paths | Reacquired | Unknown | Covered effects, authentication and shutdown checks pass | JWT response totals excluded; callback cancellation and host-effect failure matrix remain |

source instrumented internal listener values [42.747, 44.436, 44.846, 45.966, 46.122] ms; median 44.846, range 42.747–46.122, sample SD 1.365094 ms.

artifact instrumented internal listener values [14.023, 14.069, 13.761, 13.225, 14.03] ms; median 14.023, range 13.225–14.069, sample SD 0.355248 ms.

aot instrumented internal listener values [19.337, 19.151, 18.602, 19.094, 19.27] ms; median 19.151, range 18.602–19.337, sample SD 0.289520 ms.

Normal image functions admission records3.552ms in the first round;470 copy/
validate events sum0.935ms and470 dominance/borrow events sum0.523ms; initial
admission4.701ms. All per-round phase sums/counts remain in summary.json. Parent/
child scopes overlap, instrumented callbacks and unassigned work remain, and
these samples do not prove a causal improvement. Zero phase sums with zero event
counts mean the instrumented scope was absent, not that the operation is free.

Full application-ready and first valid response timings, throughput, p95, CPU
per validated response, memory, uncertainty intervals and every Node ratio and
threshold remain unknown. No new Node comparison was run or published. No
performance acceptance is inferred from structural changes or internal phases.

Retained failures: initial test compile errors corrected at declaration/order/
unused-lambda sites; the deliberate red Failure regression; initial diagnostic
count glob correction (.stderr→stderr.txt); summary extraction correction for
non-phase metadata and exact phase prefixes. None is hidden or substituted for
a successful acquisition. Acquisition helpers are unchanged reviewed copies.
Historical standalone IR test source was adapted to the new topology API but
its complete harness was not executed or claimed; active product/type/compiler
checks are separate evidence. JWT shell responses and exit status are not all
retained/asserted and are excluded from quantitative totals. Worker checks prove
active timer-loop SIGTERM0, not all callback cancellation outcomes.

Next address retained runtime-body copies and independent local/linked table
storage using measured image function admission cost, without restoring duplicate
wire bodies or adding eligibility caches/selectors. The complete five-tier,
semantic package, lifecycle/GC/cancellation/effects and performance gate remains
unfinished. Goal stays active.

## Canonical admission storage — 2026-10-15

Evidence: `docs/plan/evidence/canonical-admission-storage-20261014T212137Z`.
Final ordinary producer SHA-256: `7c9cca8378d36a8995dfb5a4027e492376f2accba25bc70260851c927a95c327`.
The preceding topology cohort is historical after this runtime change. Baseline
and final binaries are retained. Diagnostic source-round-1 is excluded from
final response/timing totals. Final source2–6, artifact1–5 and AOT1–5 use fresh
packages, current installed stdlib and identical application/dataset inputs.

The confirmed owner duplication was persistent admitted_functions_ retaining
complete Function CFGs alongside canonical CheckedFunctionTables. Only linking
read those graphs; execution used canonical body certificates. Linking copied
and then patched every duplicate instruction from already relocated canonical
tables. The vector and its full-graph accessor are retired. Source generations
retain compact scalar argument facts only. Linking reconstructs temporary
verification graphs through admit_cfg_function on the relocated canonical body;
no full Function graph is copied from another owner or retained after admission.

Public publication no longer accepts a precomputed Function vector or caller
validation skip boolean. The duplicate-graph comparison verifier and source
skip flags are retired. Capture and program-body checks now run on every
canonical reconstruction. Internal linked publication carries only freshly
constructed temporary graphs and authenticated relocated transfer facts, not
an alternate runtime/body authority. Image complete-body/dense-root admission
and source lazy-declaration contracts remain distinct and checked. Deferred
publication refreshes compact scalar facts with its canonical body transaction.

Design comparison and boundaries: `docs/design/vj-canonical-admission-storage-2026-10-15.md`.
[LLVM analysis invalidation](https://llvm.org/docs/NewPassManager.html) informed
the implemented separation of canonical IR from derived facts: body rewrites
and materialization refresh admission facts; no graph cache was introduced.
This is VJ's design application, not a claim that LLVM has the same body format.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Blog1.0.0 ordinary source diagnostic | Two155-function publication events: each386 blocks/1522 instructions/270,891 vector payload bytes/1305 scalar bytes; one470-function event:403 blocks/1556 instructions/336,879 payload bytes/1903 scalar bytes; ratios unknown | Removed diagnostic counters, baseline snapshots and65 full response/SQL/SIGTERM0 checks; high structural confidence | Second full CFG owner retained beside canonical tables; linker copied and patched that duplicate | Retain scalar argument facts; reconstruct temporary verification graphs from canonical bodies | Implemented; marker absent from final binary | Retire duplicate persistent CFG allocations; RSS/time/CPU improvement unknown | Scoped product and representative gates pass | Independent local/linked canonical table copies and temporary verification allocation remain |
| Scalar fact extraction/materialization | OOM preserves rows, retry succeeds; published deferred row equals Function/Int/Function/Int; ratios unknown | Active Fast/Safe test and C++ review | New outer allocation could previously partially commit refreshed proof fields | Allocate/extract before nonallocating proof commit; refresh body row before literal commit | Implemented and reviewed | Transactional failure correctness; speed unknown | Focused allocation and deferred refresh tests pass | Broader concurrent generation snapshot/link/refresh gate |
| Canonical source/image/linked admission | Public duplicate Function/skip API and comparator absent; capture/body checks always execute; ratios unknown | Final headers, scoped diff, product/compiler/invalidation/GA and review | Multiple graph authorities and proof skip contract | One canonical constructor and transient checking model | Implemented | Maintainability and stronger proof boundary; startup effect unknown | Current covered semantic/host/root/artifact checks pass | Full replacement semantic package/tier matrix |
| Product and GC Fast/Safe | All four suites pass; ratios unknown | Current-source bounded build/test logs | Removal must preserve closure, roots, calls, async and failure behavior | Existing shared runtime/lifecycle model | Verified | Unknown | All covered checks pass | Full portable GC/lifecycle/cancellation/effect acceptance |
| Blog1.0.0 source rounds2–6 |325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Full status/body/header/SQL/exit0 oracle, current producer/app/stdlib identities | Source admission independent from checked/AOT restoration | Keep lane and generation separate | Reacquired | Unknown | Covered request/SQL/SIGTERM checks pass | Source-cold independent performance acceptance unknown |
| Blog1.0.0 checked rounds1–5 |325 validated responses; each8952 native runs/47 handoffs; ratios unknown | Fresh v14 package and current producer/input identities | Image must not depend on a retained Function owner | Canonical construction and persisted type facts | Reacquired | Unknown | Covered requests and shutdown pass | Artifact startup/steady metrics unknown |
| Blog1.0.0 AOT rounds1–5 |325 validated responses; each7476 native runs/47 handoffs; ratios unknown | Fresh v14 package and native-image activation/authentication traces | Optional AOT must share body/GC/fallback model | Same package/runtime contract | Reacquired | Unknown | Covered requests and shutdown pass | Complete AOT semantics and independent thresholds unknown |
| Shared captures, four ordinary lanes | Five rounds each;7500 checked call results per lane; ratios unknown | Exact oracle and current source/product/fresh package hashes | Canonical reconstruction must retain captures and relocation | Source/artifact/AOT-source/AOT-artifact paths | Reacquired | Unknown | Four lanes pass | Broader concurrent ownership and failure matrix |
| AOT JWT HTTP/SQL and worker | Mutations/deletions/site title, scheduled publish, integrity and active-loop SIGTERM0 pass; ratios unknown | Retained env, packages, logs, DB and post-run audit | Read-only responses do not prove side effects/background work | Real listener/worker product paths | Reacquired | Unknown | Covered authentication/effects/shutdown checks pass | JWT totals excluded; callback cancellation and host failures remain |

source instrumented internal listener values [44.164, 46.777, 46.908, 47.077, 46.512] ms; median 46.777, range 44.164–47.077, sample SD 1.204947 ms.

artifact instrumented internal listener values [13.915, 13.337, 13.973, 13.932, 14.169] ms; median 13.932, range 13.337–14.169, sample SD 0.312191 ms.

aot instrumented internal listener values [18.292, 19.027, 19.065, 19.218, 18.396] ms; median 19.027, range 18.292–19.218, sample SD 0.423603 ms.

Diagnostic vector payload uses element capacities and sizeof, including
embedded vector metadata, excluding allocator headers. Events are not proof that
all bytes coexist, and neither event sums nor logical removal measure RSS. Final
compact fact payload/RSS change was not measured. Internal phase sums and event
counts are retained; parent/child scopes overlap, callbacks and unassigned costs
remain. Zero event counts mean absent instrumentation, not free operations.
No causal startup/CPU benefit is claimed from these five-round samples.

Full ready/first-valid-response timings, throughput, p95, CPU per validated
response, memory, uncertainty intervals and every Node ratio/threshold remain
unknown. No new Node comparison was acquired. Previous results are historical.

Retained failure: a compile initially still supplied the retired private boolean;
the owning call site was corrected. Review found allocation-after-proof-refresh;
local staging and focused OOM/retry resolved it. Earlier initial scoped tests
precede final cleanup and are not final producer evidence. Acquisition helpers
are unchanged reviewed copies. clang-tidy/cppcheck unavailable on PATH. Historical
IR standalone harness is not claimed as executed. JWT shell responses and server
exit status are not all retained/asserted; requests are excluded from validated
quantitative totals. Worker observes active timer-loop SIGTERM0, not all callback
cancellation. Linking/whole-owner refresh during concurrent lazy-table mutation
is not covered and remains a full generation-concurrency gate.

Next consolidate canonical table snapshots/relocation views and transient
verification work using current admission attribution. Do not restore a second
Function owner, old codec, skip flag or tier eligibility cache. Complete five-tier
semantics, packages, lifecycle/cancellation/GC/effects and every independent
performance acceptance remain incomplete. Goal stays active.

## Exact function references and paired generation publication (2026-10-15)

Goal-turn result: progress. Evidence: `docs/plan/evidence/function-value-ownership-20261014T213847Z/`.
The preceding admission-storage cohort and this cohort's root-level application
acquisitions are historical after publication refinements. Current acquisition
is `final-acquisition/`, producer SHA256 `3c413840bf0b7a75a0eb4dd3f0007c6439e4ffc3b1612fcc4ab00ec8612e1a1e`.
The guarded GA build changed binary identity before application acquisition;
pre-GA and post-GA binaries are retained separately. Per-round identities
authenticate the post-GA producer. Function/JWT checks were reacquired after
identity reconciliation. Exact implementation hashes cover3134 current files.

The confirmed correctness root was package-count inference for eager FUNCTION_ID
and signature/symbol candidate scanning for deferred external targets. Identical
signatures cannot establish ownership. A three-package active regression failed
before implementation. Direct-call and function-value relocations now carry
explicit package/symbol identity and reference kind. Compiler lowering retains
its exact dependency closure; component relocation resolves its admitted slots.
One strict VJLK4 metadata codec replaces versions1–3. The outer execution format
remains14; semantic interface schema is independent. This applies LLVM JITLink's
explicit typed target-edge principle to VJ semantic references; design and source:
`docs/design/vj-function-reference-ownership-2026-10-15.md` and
https://llvm.org/docs/JITLink.html.

Review uncovered component-only deferred proof lifetime, repeated compiler-owner
registration, mismatched canonical pointer capability, and generation-blind reuse.
All four are corrected. Source publication commits immutable body and reference
proof together; freeze reads body/type facts under publisher-order locks.
Components retain the same canonical body/proof. Compiler jobs retain their own
private lowering resources; the canonical projection is not a second job owner.
Generation-authenticated lookup retains the current compiler publication under
one mutex. Runtime activation validates complete ordered reference catalogs.
No additional native eligibility cache or execution selector was introduced.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Three-package checked function values, equal target signatures | Returns44 from declared third package; permutation maps correctly; ratios unknown | Active product Fast/Safe; retained red regression; high scoped confidence | Exactly-two-package inference and signature-based owner guessing | Explicit typed package/symbol references | Implemented and reviewed | Correct owner selection; speed unknown | Permutation, VJLK4 flags/version/truncation gates pass | Real multi-manifest three-package VJ workload matrix |
| Deferred source generation reused by components | Same immutable body/proof;10 allocation failures recover; ratios unknown | Active sequential/concurrent freeze and registry-demand tests; high scoped confidence | Proof outlived first component only; projection duplicated compiler owner | Paired source publication and retained compiler result | Implemented and reviewed | Correct reuse and rollback; speed unknown | Two-component activation, six malformed catalogs and stale-generation rejection pass | Broad concurrent linking and full-owner refresh |
| Product and GC Fast/Safe | Four suites pass; ratios unknown | Current-source guarded logs and scoped C++ review | Changed ownership must preserve roots, calls and lifecycle | Existing shared package/runtime boundaries | Verified | Unknown | Covered checks pass | Complete replacement correctness/lifecycle matrix |
| Blog1.0.0 ordinary source, five rounds |325 validated responses;8952 native runs/47 handoffs per round; ratios unknown | Full status/body/header/SQL/exit0 oracle and current identities | Source publication must authenticate exact references | Ordinary source lane | Reacquired | Unknown | Covered semantics/shutdown pass | Independent source-cold performance acceptance unknown |
| Blog1.0.0 checked artifact, five rounds |325 validated responses;8952 native runs/47 handoffs per round; ratios unknown | Fresh v14/VJLK4 package and current producer | Persisted references must match canonical bodies | One checked package format | Reacquired | Unknown | Covered semantics/shutdown pass | Artifact startup and steady metrics unknown |
| Blog1.0.0 optional AOT, five rounds |325 validated responses;7476 native runs/47 handoffs per round; ratios unknown | Fresh native package and activation traces | Optional native image must share checked identity | Same runtime contract | Reacquired | Unknown | Covered semantics/shutdown pass | Complete AOT semantics and thresholds unknown |
| FunctionReferenceOwner app with std.url, four ordinary lanes | Five rounds each;1600 checked results per lane; ratios unknown | Exact output plus320 in-program oracles per round and producer/package hashes | Deferred imported function-value ownership | Explicit exact dependency closure | Reacquired after producer reconciliation | Unknown | Source/artifact/AOT-source/AOT-artifact pass | This real fixture has two owners; three-owner gate is C++ |
| SharedCaptureOwner, four ordinary lanes | Five rounds each;7500 checked results per lane; ratios unknown | Current source/product/fresh package identities | Ownership/root contracts must survive new references | Existing canonical capture model | Reacquired | Unknown | Four lanes pass | Wider cancellation/concurrent ownership matrix |
| AOT JWT listener and worker | HTTP mutation/deletion/settings assertions, retained SQL/integrity, scheduled publish and active-loop SIGTERM0 pass; ratios unknown | Shell logs, database audit, worker oracle; scoped confidence | Read-only responses do not prove effects/background work | Real product paths | Reacquired | Unknown | Covered checks pass; JWT excluded from quantitative response totals | Full HTTP history/server exits and callback cancellation remain incomplete |

source instrumented internal listener values [43.483, 46.387, 46.583, 47.78, 46.78] ms; median 46.583, range 43.483–47.780, sample SD 1.612181 ms.

artifact instrumented internal listener values [14.005, 14.949, 15.063, 14.442, 14.971] ms; median 14.949, range 14.005–15.063, sample SD 0.451614 ms.

aot instrumented internal listener values [20.117, 20.204, 18.84, 20.256, 20.07] ms; median 20.117, range 18.840–20.256, sample SD 0.595547 ms.

These instrumented internal times are attribution only. Full application-ready
and first-valid-response times, throughput, p95, CPU per validated response,
memory, uncertainty intervals, every Node ratio and independent threshold remain
unknown. No new Node comparison was acquired. No causal performance improvement
is claimed. Ordinary final Blog package sizes:4,518,290 bytes checked and
10,346,606 bytes AOT.

Retained failures include the baseline three-package rejection, intermediate
compile/test failures, an invalid GC step spelling, and invalidation acquisition
with adjacent-artifact selection incorrectly disabled. The latter was corrected
in the orchestration environment; normal product invalidation passes. The initial
pre-GA producer assumption was rejected by final hash checking; individual Blog,
capture and worker identities authenticate post-GA acquisition. Both binaries,
original summaries and reconciliation are retained. Helpers are unchanged
reviewed copies; clang-tidy/cppcheck unavailable on PATH.

This is core package/runtime correctness for backend and automation applications,
with explicit identities and failure provenance for agent repair. Canonical local
and linked body copies, transient verification allocation, concurrent linking/full
owner refresh, full five-tier semantics and every independent performance gate
remain unfinished. Continue from measured canonical storage/publication costs;
keep the goal active and do not run Node comparisons before the complete gate.

## Checked generation read and refresh boundary (2026-10-15)

Goal-turn result: progress. Evidence: `docs/plan/evidence/generation-read-boundary-20261014T222552Z/`.
Previous function-reference evidence is verified historical after this runtime
change. Final ordinary producer SHA256 `4255b6f3a37d4cbe461a7a5b92c12146fc6418a54a8015a59f668a379d6cd236` is retained beside
the baseline binary; identity was captured after GA's guarded build and verified
unchanged after all application acquisition. Exact source identities cover3133
implementation files; current app/stdlib, configurations, packages and databases
are archived independently of product caches. No queue was reactivated.

Confirmed root: linked publication borrowed mutable package body/capture/literal
and transfer/scalar facts without participating in source publication exclusion.
Optimized republication copied or linked those owners without protection. Whole
admission refresh rebuilt facts outside body exclusion and committed transfer,
aggregate-layout and scalar facts through different boundaries. The active red
held-view regression observed linking finish while the publisher lock was held.
This proves the missing synchronization boundary; it is not a runtime benchmark.

Choose ordered source read scopes over another deep IR snapshot or optimistic
reads of reallocating vectors. Source addresses are sorted and aliases deduplicated;
each owner acquires body then facts. Borrowed linking/certificate reads use that
scope, then release it before diagnostic callbacks and output admission. Single
source optimization protects its existing table copy; linked optimization reads
async shape from its canonical output. Complete refresh prepares all derived
facts and commits them without allocation under the same lock order. No extra
IR authority, runtime selector, compatibility adapter or eligibility cache.

Design: `docs/design/vj-generation-read-boundary-2026-10-15.md`. The implemented
shared-owner exclusion follows the isolation/synchronized mutable-IR principle
in [LLVM's programmer manual](https://llvm.org/docs/ProgrammersManual.html#achieving-isolation-with-llvmcontext)
and visibility through synchronization discussed in the
[JVM memory model](https://docs.oracle.com/javase/specs/jls/se24/html/jls-17.html#jls-17.4.5).
This is a VJ design application, not an assertion of Java/LLVM ABI equivalence.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Two-package checked generation synchronization oracle | Four held-view lanes;16 reverse-order pairs;duplicate-owner rejection;32 publication races; ratios unknown | Active final Fast/Safe and baseline red; high scoped confidence | Link/optimization bypassed publisher exclusion | Ordered deduplicated owner read scopes | Implemented and reviewed | Coherent borrowed generation reads; speed unknown | Linking, single/linked optimization and complete refresh respect lock; coherent lazy/complete snapshots pass | Repetitions do not force every interleaving; race-detector gate unverified |
| Linking and full fact refresh allocation failures |263 link and66 refresh failures recover; ratios unknown | Active final Fast/Safe with nonempty Record layout; high scoped confidence | Partial guard acquisition or split derived-fact commit could expose invalid state | RAII read scopes; allocate before nonallocating fact commit | Implemented and reviewed | Failure correctness; timing/memory effect unknown | Locks release; scalar, transfer and aggregate layout remain valid after every outcome | Broader concurrent compiler lowering and owner construction |
| Product and GC Fast/Safe | All four suites pass; ratios unknown | Guarded current-source logs and C++ review | Ownership synchronization must preserve shared execution model | Existing checked runtime boundaries | Verified | Unknown | Covered roots/calls/async/lifecycle checks pass | Complete replacement semantic/tier/lifecycle gate |
| Blog1.0.0 ordinary source, five rounds |325 validated responses;8952 native runs/47 handoffs per round; ratios unknown | Full status/body/headers/SQL/exit0 oracle and current input identities | Source generation linking must preserve request behavior | Ordinary product source lane | Reacquired | Unknown | Covered requests and shutdown pass | Independent source-cold startup thresholds unknown |
| Blog1.0.0 checked artifact, five rounds |325 validated responses;8952 native runs/47 handoffs per round; ratios unknown | Fresh v14/VJLK4 package and final producer | Artifact admission must retain canonical identity | Existing shared package contract | Reacquired | Unknown | Covered requests and shutdown pass | Artifact startup and steady metrics unknown |
| Blog1.0.0 optional AOT, five rounds |325 validated responses;7476 native runs/47 handoffs per round; ratios unknown | Fresh native package and activation traces | Optimized publication must snapshot consistent owners | Protected copy/link and canonical async shape | Reacquired | Unknown | Covered requests and shutdown pass | Complete optional AOT semantics and thresholds unknown |
| SharedCaptureOwner, four ordinary lanes | Five rounds each;7500 checked call results per lane; ratios unknown | Exact oracle and source/product/package hashes | New owner scopes must preserve captures/roots | Existing canonical ownership | Reacquired | Unknown | All four lanes pass | Wider cancellation/ownership matrix |
| FunctionReferenceOwner with std.url, four ordinary lanes | Five rounds each;1600 checked results per lane; ratios unknown |320 in-program checks per round plus exact output and hashes | Imported function values must survive consistent generation reads | Existing exact dependency identity | Reacquired | Unknown | All four lanes pass | Real three-manifest closure matrix remains unfinished |
| JWT listener/SQL and AOT worker | HTTP mutation/deletion/settings assertions, deleted objects absent, integrity, scheduled publish and active-loop SIGTERM0 pass; ratios unknown | Shell logs, SQL audit and worker oracle; scoped confidence | Read-only requests do not prove effects/background work | Real product listener/worker | Reacquired | Unknown | Covered checks pass; JWT excluded from response totals | Full HTTP history/server exits and callback cancellation incomplete |

source instrumented internal listener values [43.05, 46.821, 47.236, 48.767, 46.062] ms; median 46.821, range 43.050–48.767, sample SD 2.110376 ms.

artifact instrumented internal listener values [14.026, 14.94, 14.696, 14.64, 14.272] ms; median 14.640, range 14.026–14.940, sample SD 0.363036 ms.

aot instrumented internal listener values [20.378, 19.932, 19.448, 19.764, 20.087] ms; median 19.932, range 19.448–20.378, sample SD 0.348174 ms.

These internal instrumented values are attribution only. Full application-ready
and first-valid-response measurements, throughput, p95, CPU per validated response,
memory, uncertainty intervals, all Node ratios and independent thresholds remain
unknown. There is no causal performance improvement claim and no new Node comparison.

Review found no scoped blockers; it identified missing aggregate rollback checks,
which were added with a nonempty record layout. Diagnostic-return OOM failures
are tested alongside thrown bad_alloc. Held-view/repetition checks support the
scoped boundary but do not prove all interleavings or replace race detection.
clang-tidy/cppcheck are unavailable on PATH. Acquisition helpers are unchanged
reviewed copies. Initial primitive-only tests precede the final layout assertions
and are retained as intermediate evidence. The deliberate baseline ABRT is kept.

Complete semantic packages, all five tiers, lifecycle/cancellation/GC/effects,
portable concurrency and independent performance acceptance remain unfinished.
Physical local/linked canonical copies and temporary admission graphs remain
confirmed architecture debt. Continue attributing those costs through current
ordinary workloads, with no restored full-Function owner or benchmark selector.
Goal stays active.


## Manifest-owned resolution baseline, 2026-10-15

Evidence: `docs/plan/evidence/semantic-multi-package-20261014T223912Z/`.
Producer SHA256: `4255b6f3a37d4cbe461a7a5b92c12146fc6418a54a8015a59f668a379d6cd236`.
The runtime producer is unchanged from the generation-read cohort. New fixture:
`tests/integration/multiPackageOwner/`; app1.0.0 declares blue1.0.0 and red1.0.0,
with distinct same-shaped imported function behavior. These are three logical
manifests; three execution package owners have not been established.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| multiPackageOwner app1.0.0, blue1.0.0, red1.0.0 ordinary source | Exit1 before main; performance and ratios unknown | multi-source-baseline stderr and pinned fixture; high scoped confidence | Product resolver ignores declared local dependency paths | Replace directory-candidate owner with manifest-owned graph | Proposal recorded; new fixture implemented | Correct binding; speed unknown | Failed to resolve blue | Full parser, graph, identities and runtime owner mapping |
| Undeclared blue dependency, probeApp1.0.0 | Exit0 and forbidden effect; performance and ratios unknown | undeclared-baseline raw output; high scoped confidence | node_modules fallback confers undeclared authority | Reject undeclared bindings before effects | Baseline only; replacement unimplemented | Correct dependency permissions | Failed | Negative static-graph and all-tier checks |
| Declared blue1.0.0 exporting dot only, private import | Source and artifact exit0 and forbidden private effect; ratios unknown | private-declared-baseline and private-declared-artifact-baseline; high scoped confidence | Subpath resolution bypasses exports | Exact public export map and private root boundary | Baseline only; replacement unimplemented | Correct package encapsulation | Failed independently of undeclared-dependency case | Relative/absolute/symlink escape and full schema checks |
| Manifest-only dependency removal with adjacent checked artifact | Both ordinary launches decode artifact and print marker; ratios unknown | manifest-invalidation-observation with raw traces; high scoped confidence | Source-file inventory excludes manifest and binding identity | Include complete resolution inputs in artifact identity | Baseline only; replacement unimplemented | Correct invalidation; startup cost unknown | Failed | Manifest changes, new boundaries and symlink rebinding matrix |

The initial invalidation audit assertion referenced a phase not emitted by this
producer. Corrected assertions use the actual execution-image/table decode phases;
all VJ commands completed normally. The diagnostic error and raw acquisitions are
retained. Bounded VJLK4 header observations are not a complete decoder or proof of
logical package ownership. Research/design remains a proposal and does not count
as implemented progress. No runtime change was made in this cohort; prior runtime
evidence applies only to its exact unchanged inputs. Full replacement correctness
gate fails at package discovery, permissions and invalidation. No new Node
comparison was run. Every scored performance metric and ratio remains unknown.

Next work replaces the real compiler resolution owner and identity inputs together,
then verifies real multi-package closure behavior across ordinary tiers. The native
rooted-frame cursor contract continues independently of the completed env task;
no additional whole-function eligibility cache is introduced. Goal stays active.


## Source package resolution owner replacement, 2026-10-15

Evidence: `docs/plan/evidence/manifest-resolution-replacement-20261014T225422Z/`;
exact producer hash is in producer.json. Old package_manifest and resolver owners
were replaced; module and loader fallback chains were removed. The C++ review
identified dangling boundary and standalone authority defects; both were fixed and
verified. clang-tidy/cppcheck are unavailable. Focused compilation uses C++20,
-fno-exceptions and all standard warnings. No commit, push or release was made.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| multiPackageOwner app1.0.0 with blue1.0.0/red1.0.0 | Source, artifact and AOT each validate 320 in-program results and exact marker; ratios unknown | accepted-* final-producer logs, hashes and source snapshot; high scoped confidence | Directory-candidate resolver ignored declared paths | One strict manifest/schema and declared public binding owner | Source resolver implemented, reviewed and rebuilt | Correct deterministic imports; speed unknown | Scoped ordinary lanes pass | Three actual execution owners, tier/invalidation matrix unfinished |
| Declared public/undeclared/private/absolute/existing relative probes | Public exits0; four negative paths exit1 without effect; ratios unknown | accepted-public/private/absolute/relative/undeclared; high scoped confidence | Legacy search, exports bypass and loader raw-path fallback | Policy rejection is terminal; exact exports and canonical containment | Implemented | Correct package permissions on uncached source graph | Scoped source checks pass | Cached-artifact authority still bypasses changed bindings |
| Standalone and malformed/dangling boundary oracle | 800 concurrent resolutions, schema rejection, fixed-root and outside-source checks pass; ratios unknown | final-focused-build/run and C++ review | Per-importer authority and dangling exists checks | Retained immutable session roots, directory-entry presence | Implemented | Correct lifetime and root policy | Focused tests pass; valid entry control and two malformed/dangling negatives pass | Exhaustive race/OOM, workspace schema and symlink invalidation matrix |
| Product component Fast/Safe; compiler/product owner; source capture/reference | Covered suites and source oracles pass; ratios unknown | product-fast/safe, accepted-compiler/product-owner, accepted-capture/reference | Replacement must preserve checked package/call contract | Same current runtime tiers | Verified scoped regressions | Unknown | Covered checks pass | Blog/Express/lifecycle full gate needs current reacquisition after identity migration |
| Fresh artifact manifest-only dependency removal | Ordinary launch decodes artifact and executes after dependency removal; ratios unknown | final-invalidation-observation and raw trace; high scoped confidence | Source-file artifact inventory excludes package permission identity | Next replace artifact input identity with resolution authority | Not yet implemented | Correct invalidation; timing cost unknown | Failed on final producer | Manifests, bindings, absent boundaries, symlinks and logical package partitions |

Initial entry-negative probes had invalid language import/API syntax and are not
acceptance evidence. Corrected valid control and malformed/dangling variants are
retained separately. A nonexistent relative target is likewise excluded; the final
negative targets an existing private file. Intermediate producer results remain
historical inside this cohort. Runtime source changes make earlier complete app
measurements historical; no Node comparison was acquired. All independent scored
performance metrics and ratios remain unknown. The complete replacement gate
remains failed. Continue replacing artifact identity and package partition owners;
do not add an adapter, extra selector or whole-function eligibility cache. Goal
stays active.


## Resolution-owned artifact freshness, 2026-10-15

Evidence: `docs/plan/evidence/resolution-artifact-identity-20261014T230516Z/`.
Exact producer is retained in current-vj and producer.json. The real source resolver
session now supplies successful edges and immutable manifest byte/path snapshots.
The v4 sidecar replaces source-only v2/v3 admission; it uses same-resolver replay
and exact manifest set comparison. No new owner, selector or compatibility path
was added. C++ and Python reviews have no remaining scoped blockers. Current
source changes make older workload measurements historical evidence.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| multiPackageOwner app/blue/red1.0.0 ordinary source, artifact and AOT |320 checked function results and exact marker in each lane; ratios unknown | Current producer, after-source snapshot and multi-* logs; high scoped confidence | Artifact input inventory omitted authorization graph | Reuse one resolver/session contract across source and input freshness | Implemented and verified | Correct package reuse; speed unknown | Three ordinary lanes pass | Three actual execution package owners and full five-tier matrix |
| Dependency/exports/version/name/schema/nested-boundary mutations | Unchanged artifact decodes; changed inputs enter source; exact statuses/effects pass; ratios unknown | oracle-complete results and raw trace for every command; high scoped confidence | Missing manifest fingerprints and negative boundary inputs | Replay exact edges and compare immutable canonical manifest sets | Implemented | Correct invalidation | Scoped mutation and restored-input reuse pass | Portable symlink/file-race and full package identity contract |
| Dependency/export symlink retarget | New source target prints distinct exact marker after rejecting cache; ratios unknown | Two final retarget oracles; high scoped confidence | Old canonical target bytes alone do not bind source spelling | Retain original request/importer and compare replayed target | Implemented | Correct rebind | Both retargets pass | Broader filesystem concurrency and distribution contract |
| Malformed v4 sidecar and old sidecar formats | Five fallback variants plus restored artifact pass; ratios unknown | Final oracle includes digest/integer/duplicate-empty-count/oversized-line/old-format checks | Partial number/hex parses, allocating unbounded lines, ignored digest | Bounded strict parsing; no old-format adapter | Implemented and reviewed | Correct bounded rejection | Scoped malformed input gate passes | Exhaustive malformed/allocation failure matrix |
| Valid artifact substitution preserving size/mtime | Source marker proves old sidecar rejects valid different payload; restored original uses artifact; ratios unknown | Final equal-size/time producer-specific oracle; high scoped confidence | Artifact stat metadata did not pair actual payload with resolution inputs | Canonical full payload digest comparison | Implemented | Correct pairing | Both substitution and restore pass | Extra full digest pass cost unmeasured |
| Product Fast/Safe; resolver concurrency/lifetime; compiler/product owner; source capture/reference | Covered suites and exact outputs pass; ratios unknown | Guarded logs, focused -fno-exceptions build/run and owner oracles | New input ownership must preserve checked runtime contract | Immutable compiler values, no runtime value/GC changes | Verified scoped regressions | Unknown | Covered checks pass | Current Blog/Express/lifecycle complete gate not acquired |
| Acquisition timeout retention | Final timeout retains partial output and process-group terminal exit-15; ratios unknown | timeout-check-final and Python review; high scoped confidence | subprocess.run exception discarded captured output | Persist raw output/status before oracle failure | Implemented in regression harness | Evidence reliability | Independent synthetic checks pass | Not product performance or lifecycle evidence |

Initial symlink test wrongly assumed integer main return controlled CLI status;
corrected tests observe explicit different target output without changing product
semantics. A misspelled binary path and an early timeout probe are retained as
diagnostic failures. Only oracle-complete supplies final reviewed script acceptance.
Durations are command diagnostics, not scored application-ready/latency/CPU/memory
measurements. All independent performance metrics and Node ratios remain unknown;
no new comparison ran. Complete replacement correctness remains unproven. Next
replace logical semantic/execution package partition and identity; do not mistake
sidecar freshness for three manifest-owned runtime packages. Goal stays active.


## Manifest-owned semantic catalog, 2026-10-15

Evidence: `docs/plan/evidence/semantic-package-catalog-20261014T232205Z/`.
Exact baseline/final producers and source snapshots are retained. This stage replaces
input identity and establishes semantic membership inside the same checked closure;
it does not create physical runtime packages. Research from Cargo package identities
and LLVM context/module ownership was applied to this implemented boundary, not to
an unimplemented runtime partition. No commit, push or release was made.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Baseline multiPackageOwner app/blue/red1.0.0, blue-only2.0.0 mutation | Both478046-byte artifacts have identical SHA256; ratios unknown | baseline-findings + original artifacts and manifest inputs; high scoped confidence | Aggregate ad hoc identity omitted manifest bytes/name/version | SHA256 of exact admitted closure inputs plus per-package identities | Baseline owner replaced | Correct generation identity; speed unknown | Baseline disproves old identity contract | Runtime package-local owner integration |
| Current same three-manifest source fixture | Three semantic catalog packages, exact one-member mapping each;320 checked values; ratios unknown | final-catalog-observations and exact trace/output; high scoped confidence | Reachable modules had no explicit manifest membership | Catalog inside one shared checked/type universe | Implemented, reviewed and rebuilt | Correct membership without type/AST cloning | Scoped source gate passes | Physical runtime still one local aggregate owner |
| Blue private helper fixture | Blue has two exact members; app/red one each;320 checked values; ratios unknown | helper-membership and source trace; high scoped confidence | Filename/module stems do not define package ownership | Nearest admitted named manifest and module back-links | Implemented | Correct private module membership | Scoped helper gate passes | Wider discovery-order, external and failure matrix |
| Repeat and manifest-only version mutation | Repeated closure/package IDs equal; version changes IDs; checked bytes differ; ratios unknown | baseline/after artifacts, final trace and source snapshots; high scoped confidence | Old source-only input identity ignored package contracts | Tagged length-delimited SHA256 and conservative dependency closure invalidation | Implemented | Correct invalidation across cycles; speed unknown | Scoped identity gate passes | Independent SCC/interface reuse optimization not implemented |
| Standalone function reference source and std.url | Entry-anchored semantic location and320 checked values; ratios unknown | standalone-observation and exact output | Workspace metadata is not a named source package | Explicit source-entry identity; external executable owners remain separate | Verified scoped source path | Unknown | Covered source checks pass | Full external module sentinel/lifetime matrix |
| Source/artifact/AOT, capture/reference, compiler/product owner, v4 freshness and Fast/Safe | Current covered suites and exact outputs pass; ratios unknown | final-* /identity-oracle/guarded logs; high scoped confidence | Identity changes must preserve all current product boundaries | Mandatory sealed session and entry membership; raw-path identity fallback removed | Implemented and verified | Correct owning boundary; speed unknown | Scoped regressions pass | Current Blog/Express/lifecycle and full tier matrix still open |

Two failed crypto build integrations are archived; the final implementation uses
vendored SHA256 declarations and the existing product library, with no shim or
new execution selector. A source run after failed linking used the old installed
producer and is excluded. Initial VJLK4 ASCII-marker assumption is also excluded;
full baseline artifact-byte equality is independent evidence. Exact membership
observations precede the final mandatory-session guard; final producer repeats and
ordinary lanes confirm the retained catalog behavior. Native-host validation does
not prove portable linkage, allocation failure, all discovery orders or races.
All scored startup/latency/throughput/CPU/memory metrics and Node ratios are unknown;
command durations are diagnostics only. No new Node comparison ran. The stronger
closure identity still feeds one local aggregate runtime package. Next replace
function/global/initializer owner publication with exact catalog-backed package
views and retire std external-name guessing. Full goal stays active.


## Checked source function provenance and closure sealing, 2026-10-15

Evidence: `docs/plan/evidence/source-function-provenance-20261014T235155Z/`.
Final producer SHA256: `33f24ee5a18c9138952dbd238a74b19cca175c886a7a4ba4454419dc1ce8fa53`.
Source catalog bindings separate semantic package symbols from physical function
slots during compiler publication; the component/linker/codec still consume the
aggregate owner. This is source attribution, not completed runtime package migration.
No commit, push, release or Node comparison was made. Previous measurements are
historical after these source/runtime changes.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| semanticFunctionOwner app/blue/red1.0.0 |17 exact source bindings:7 named monomorphic instances,6 lambdas,4 initializers;2 source runs,1 checked artifact,1 AOT exact output pass;all scored metrics/ratios unknown | oracle-final includes exact source/declaration/local-symbol/kind oracle and lane traces;high scoped confidence | Named instances retained declaration provenance,global discovery discarded declaration-to-lambda ownership;physical table identity conflated packages | Retain origin at discovery and require exact sealed declaration membership before source admission | Implemented,rebuilt,reviewed | Correct source ownership;performance effect unknown | Monomorphic scoped gate passes | Linker/component/source jobs/owner codec still aggregate;generic matrix failed |
| Standard-library checked package production | Guarded installed producer/package build passes;startup/CPU/RSS/Node ratios unknown | stdlib-owner.trace shows old catalog only entry;closed-catalog build and retained final installed package;high scoped confidence | Sealed semantic catalog omitted reserved source module bodies consumed by lowering | Seal actual admitted checked graph,including canonical source and authenticated external modules | Implemented | Prevent unowned executable publication;extra graph pass cost unknown | Scoped std package build passes | Share canonical graph instead of repeating admission;fixed manifest-backed std identity and external export binding |
| Linked noncapturing lambda in ordinary source | Before fix exact range failure;after fix source/artifact/AOT marker and business checks pass;ratios unknown | oracle-declarations failure and oracle-final acceptance;high scoped confidence | Linked materialization treated empty capture slice start as element index | Validate start<=extent and count<=extent-start at owning publication boundary | Implemented | Correct zero-capture lambda execution;speed unknown | Scoped range gate passes | Exhaustive malformed/allocation/concurrency and portable matrix |
| Shared/nested captures,function references,multi-package references | Exact existing markers and all covered checks pass;ratios unknown | validated-existing-outputs and raw logs | Source/ownership changes must preserve existing runtime behavior | Keep one checked runtime contract and canonical resource publication | Verified scoped source behavior | Unknown | Covered regressions pass | Full current Blog/Express and lifecycle acceptance remains open |
| Product Fast/Safe;compiler/product owner;v4 freshness and invalidation | Covered suites pass;metrics and ratios unknown | Guarded Fast/Safe logs,compiler-owner,product-owner,identity-oracle,invalidation-explicit-binary | Catalog/input changes may invalidate artifacts or regress admission | Existing product gates on current producer | Verified scoped regressions | Unknown | Covered gates pass | Complete replacement correctness and all scored workload metrics |
| Optimized source catalog/lifetime transport | Implemented;independent retention oracle unknown;ratios unknown | Source diff and scoped C++ review | Optimized republish dropped newly bound catalog and lifetime owner | Carry existing immutable catalog/context/graph/generation through publication | Implemented,reviewed | Preserve ownership;speed unknown | Independent acceptance unknown | Dedicated catalog-retention/OOM oracle;methods/nested module coverage |
| Generic source calls | Current genericTwoInstances.vj fails;new generic variant fails on retained baseline and current producer;ratios unknown | generic-existing,generic-baseline and oracle-* failed input/diagnostic archives | Semantic call return type is not admitted as requested concrete result;owning root cause not yet established | Investigate semantic boundary before accepting generic source packages;no bypass | Unresolved | Unknown | Failed | Attribute actual generic type publication root cause and verify source/artifact/AOT |

Initial build include/comparator mistakes and incomplete declaration walking are
retained failures, not accepted producer evidence. The standalone retained baseline
binary finds a different std dependency context from the installed product; its
successful no-capture run is not equivalent installed-runtime baseline evidence.
The installed pre-fix linked-source failure is retained separately. Initial
invalidation invocation lacked VJ_BIN; the corrected explicit-binary environment
and successful acquisition are retained. The generic fixture variants are retained
and excluded from the passing monomorphic matrix; no generic completion is claimed.
All application-ready/first-valid-response/throughput/p95/CPU/memory values and Node
ratios remain unknown. C++/Python scoped reviews have no blockers; unavailable static
analyzers are not reported as passing. Complete replacement gate remains unpassed.
Continue actual semantic/runtime owner integration and resolve the generic correctness
gap. Goal stays active; env consolidation does not replace this mainline.


## Optional generic metadata edges, 2026-10-15

Evidence: `docs/plan/evidence/generic-optional-type-edges-20261015T001557Z/`.
Producer generations are separate: initial baseline SHA256
`33f24ee5a18c9138952dbd238a74b19cca175c886a7a4ba4454419dc1ce8fa53`;
optional-edge repair SHA256
`f12ca7f46b920091db2056dde7db0bba555a74e7ff923853835aada9ef3d19c7`;
repair plus call-fact order SHA256
`ae88928a6354cded67aaad23e9a2f921b3969ab789cf63fa4fe13b55f5fa5af9`.
The final installed producer and std package bytes are archived separately from
build caches. Product suite tests include the expanded optional-edge matrix in
ReleaseFast and ReleaseSafe. Source-state files, fixture manifests, commands,
outputs, intermediate failures and scoped review are retained. No Node comparison,
commit, push or release occurred. All scored metrics and ratios remain unknown.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Canonical generic signature substitution; maintained product suite | Four optional-field combinations, malformed constraint/default, missing required parameter/result and recursive default pass in Fast/Safe; performance/ratios unknown | red-maintained-type-edges and final-fast/safe-type-edges; high scoped confidence | Required resolution was called on absent optional metadata; discovery ignored invalid present optional edges | Preserve optional absence; validate and fold present metadata through the existing immutable type graph | Implemented and reviewed | Correct generic semantic result publication; speed unknown | Scoped type boundary passes | Complete executable generic admission is separate and still failed |
| genericTwoInstances, genericClosures, genericPackageOwner app/blue/red1.0.0 | Ordinary source fails; scored metrics/ratios unknown | baseline-generic-source, two-instances/generic-closures/generic-three-packages, call-first-*; exact failures retained | Optional-edge defect fixed; callable-use discovery preceded checked call references; executable type graph now rejects an uninstantiated function root | Publish existing authenticated call facts first; keep generic type-graph guard strict; attribute concrete call signature versus template body-root publication next | Call-fact ordering implemented/reviewed as intermediate; next type-root boundary unresolved | Correct instantiation ownership; performance effect unknown | Generic source/artifact/AOT gate failed; artifact/AOT not attempted for failed source | Exact failing root attribution; declaration template versus instance/value distinction; global calls and multi-instance forwarding |
| semanticFunctionOwner app/blue/red1.0.0 | 17 exact bindings; source/repeat/artifact/AOT pass; all scored metrics/ratios unknown | monomorphic-oracle exact marker, canonical declaration/kind/local-symbol checks; high scoped confidence | Generic changes may disturb monomorphic ownership and admission | Retain ordinary product lanes and exact existing provenance oracle | Verified on final producer | Preserve existing behavior; speed unknown | Scoped regression passes | Logical runtime package migration and complete representative workload gate |

The unsupported `test-generics` build step failed before running a test and is
excluded from correctness evidence. Its new temporary historical unit edits were
removed byte-for-byte; the regression belongs to the maintained component product
suite. Safe build vendor extension warnings are retained and are not test failures.
The type repair preserves generic binder metadata, original source nodes and
required-edge rejection. It does not weaken checked admission, add a compatibility
path or change GC, cancellation, lifecycle, host effects or shutdown.

Next continue the executable generic type-root publication boundary under
`docs/design/vj-optional-type-substitution-edges-2026-10-15.md`. The full goal remains
active, and `.env` work does not redirect this mainline.


## Executable generic roots and instance references, 2026-10-15

Evidence: `docs/plan/evidence/executable-generic-roots-20261015T003238Z/`.
Final producer SHA256:
`4eefba50a351639fd749c1e8455e5af2877e472b4fae4ba6a645683732a585f9`.
The previous goal turn was progress: its confirmed optional-edge repair exposed the
next execution type-root boundary. This cohort replaces root classification at the
semantic owner, stops exporting substitution memoization as executable roots, retires
shared template reference writes and their structure index, and keeps concrete
references in the existing instance snapshot. No additional body/eligibility cache
or alternate execution selector was added. Scored results from prior producers are
historical; no new Node comparison, commit, push or release occurred.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Ten pinned generic/concrete-value cases; standalone entry identities and genericPackageOwner app/blue/red1.0.0 | 20 validated source runs,10 artifact runs,10 AOT runs; exact outputs/status; scored metrics and ratios unknown | generic-oracle-final retained fixtures, commands, traces, producer and acceptance; high scoped confidence | Declaration templates and substitution working cache were exported as executable roots | Finalize one execution-root contract from authenticated facts for functions/globals; keep template/cache state outside execution graph | Implemented,rebuilt,reviewed | Correct generic execution; speed and memory effect unknown | Covered source/artifact/AOT matrix passes | Generic methods/constraints/aliases and complete representative apps are not proved |
| Nested array and closure instance lowering | Exact generic array/closure output passes all three lanes; ratios unknown | red-snapshot,roots-only failed cases,generic-oracle-final,product-fast/safe | Frozen memo rejected already materialized concrete outputs; capture loads queried raw declaration-variable type | Concrete output identity lookup in existing instance memo; resolve capture type before canonical anchor lookup; enforce concrete argument capture boundary | Implemented and reviewed | Correct capture/aggregate roots; performance effect unknown | Scoped idempotence/unseen-node/symbolic-argument and execution gates pass | Full concurrent/OOM/portable matrix remains separate |
| Generic-to-generic forwarding and global calls | Both specialization orders and global initialization outputs pass source/artifact/AOT; ratios unknown | forwarding,forwardingReverse,globals final case records | Per-template body summary held instance-specific callable IDs; global calls had no function call-fact index | Retire shared-summary reference mutation/index; consume the frozen instance's checked reference; authenticate global calls through admitted summary | Implemented and reviewed | Exact per-instance dispatch; speed unknown | Covered dispatch/initialization gates pass | Runtime logical/physical package partition still aggregate |
| Generic uninstantiated independent function value | Exact exit1 and required rejection,empty stdout; ratios unknown | generic-oracle-final/negative records | Independent values cannot borrow type arguments from another call | Preserve concrete argument and complete-instantiation guards | Verified | Correct rejection before effects | Scoped negative gate passes | General generic function-value feature contract remains open |
| semanticFunctionOwner app/blue/red1.0.0; compiler/product owners; Fast/Safe component product | Monomorphic17-binding source/repeat/artifact/AOT regression and covered owner/Fast/Safe gates pass; all scored metrics/ratios unknown | monomorphic-oracle-final,compiler-owner,product-owner,product-fast/safe | Root/reference ownership changes must preserve admitted product behavior | Existing ordinary lanes and maintained owner gates | Verified scoped regressions | Unknown | Covered gates pass | Complete replacement correctness,Blog/Express and all scored measurements remain open |

Retained intermediate failures include the obsolete sealed-template reference guard,
raw capture anchor lookup and the red snapshot test. The Python review reproduced
callsite misattribution passing the initial token-prefix oracle; the final oracle
requires exact declaration offsets and fixed local declaration/kind mapping, and
independent invalid callsite/permutation probes are rejected. No intermediate
failure or earlier incomplete oracle is final acceptance evidence. Static analyzers
were unavailable, and vendor extension warnings are retained. The copied native
source/build/fixture snapshot and installed package bytes have authenticated hashes;
this is not a reconstructed toolchain/vendor build or portable release claim.

Continue semantic package logical identity integration with the runtime/linker and
owner codec. The complete replacement correctness gate remains unpassed and the
full goal stays active. Ready/first-valid-response/startup/throughput/p95/CPU/memory
and Node ratios all remain unknown. `.env` consolidation does not redirect the mainline.


## Explicit logical binding layout, 2026-10-15

Evidence: `docs/plan/evidence/explicit-function-layout-20261015T004921Z/`.
Final producer SHA256:
`5f270fa61e0b450fe3bd7e63ed21ed02aabdc21871fecde1953564f990c662cd`.
Previous turn was progress: generic execution-root ownership replacement and its
exact ten-case ordinary source/artifact/AOT matrix. Current work removes package
order/prefix inference from runtime body binding. One ordered metadata contract
now records physical slot owners, dependency publication retains it, and table
linking explicitly publishes new order when physical input placement changes.
No compatibility adapter, alternative execution selector, duplicated runtime or
extra whole-function eligibility cache was added. VJLK5 strictly replaces VJLK4;
current installed artifacts were rebuilt. No commit/push/release/Node comparison
occurred. Prior producer measurements are historical after this change.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Five bodies,three explicit package IDs; physical A0,B0,A1,C0,B1 | Exact bidirectional ownership,result44,codec and optimized generation pass; scored metrics/ratios unknown | red-interleaved-canonical,product-fast/safe; high scoped confidence | Decoder discarded ordered identity rows and runtime reconstructed physical slots from package counts/order | Retain immutable ordered rows; component binds row ordinal directly; package views use exact slots | Implemented and reviewed | Correct interleaved ownership; performance unknown | Covered Fast/Safe gate passes | Semantic catalog identities still not used by ordinary runtime metadata |
| One explicit package,int/bool physical permutation | Both local signatures and codec restore retain exact slots; ratios unknown | product-fast/safe; high scoped confidence | Single-package unit used identity slot arithmetic even after global map became explicit | Shared-table units use mapped views for one or many packages | Implemented and reviewed | Correct signature capability lookup; speed/memory unknown | Scoped permutation passes | Async permutations and wider deferred-source execution |
| Metadata/owner VJLK5 validation | Huge/sparse symbols,wrong primary counts,VJLK4,duplicate/out-of-range views and inconsistent frozen maps reject;9 insertion/order allocation failures recover | product-fast/safe and review; high scoped confidence | Max-symbol allocation could request huge storage; direct metadata lacked primary-count validation; membership/row publication needed paired rollback | Cardinality-based density/bounds before allocate; exact primary total; transactional set/ordered-row publication | Implemented and reviewed | Bounded rejection and atomic failure; performance unknown | Covered strict negative/OOM gate passes | Full concurrency/allocation/portable matrix remains separate |
| Ten generic/concrete workloads; genericPackageOwner app/blue/red1.0.0 |20 validated source runs,10 artifact runs,10 AOT runs; negative generic function value rejects; exact17 source bindings;metrics/ratios unknown | generic-oracle/current producer and traces; high scoped confidence | Owner schema/runtime map change must preserve generic execution and source attribution | Ordinary product lanes with exact pinned outputs and declarations | Verified | Preserve behavior; speed unknown | Covered regression passes | Runtime/global logical package ownership and full app gate |
| semanticFunctionOwner app/blue/red1.0.0; compiler/product owner;artifact identity/invalidation | Source/repeat/artifact/AOT17-binding regression and covered owner/freshness gates pass; all scored metrics/ratios unknown | monomorphic-oracle,compiler-owner,product-owner,identity-oracle,invalidation | New owner version and ordering may invalidate old artifacts or alter dependencies | Strict rebuilt artifacts; existing exact identity/freshness gates | Verified | Correct invalidation; speed unknown | Covered gates pass | Complete replacement correctness,source-cold/artifact scored startup and other metrics |

Initial invalid direct-call fixtures are excluded from owner-defect acceptance.
The corrected red reproduces wrong function_identity after successful table and
component publication. The historical primary-selection fixture now explicitly
publishes its swapped physical order. Review's three blockers were fixed and
re-reviewed. Raw failures and vendor warnings remain archived; unavailable static
analyzers are not reported as passing. Copied source/build inputs and installed
package bytes are authenticated; toolchain/vendor reconstruction remains separate.

The next confirmed ownership gap is compiler metadata construction: it still uses
`CheckedFunctionId{aggregatePackage,physicalIndex}` although a sealed semantic function
catalog already exists. Replace this at the owning source/linker/storage boundary,
including globals and exact external exports. Runtime table storage must retain one
checked closure with exact semantic package views, not duplicate bodies or infer
owners by names or layout. Express-shaped HTTP/Blog and all scored current
ready/response/startup/throughput/p95/CPU/memory evidence remain open. Full goal stays
active; `.env` work does not redirect this mainline.


## Semantic runtime storage input and canonical package views (2026-10-15)

Evidence: `docs/plan/evidence/semantic-runtime-storage-20261015T011930Z`.
Current producer SHA-256: `78c11e9cb902e3884d169f331907fe5259a1808def1edf3edfff4aaaa82913a0`.
Previous turn was progress: explicit function layout, strict VJLK5 and its scoped
ordinary source/artifact/AOT gates. The previous producer and results are historical
for the current implementation. This acquisition replaces the linker's package-per-
table input with mandatory explicit logical rows, publishes canonical reference
signature words, and makes every package capability view borrow the final linked
program. Strict VJLK6 replaces the old local/global signature-domain transport.
Optimized publication snapshots the current canonical generation under ordered
owner locks, preserves logical body rows, retains lowering lifetimes and re-admits
rewritten tables. It no longer rebuilds execution ownership from retained package
ranges. No compatibility adapter, new execution selector, benchmark path or extra
whole-function eligibility cache was added. No commit, push or Node comparison ran.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Five bodies; package digest prefixes201,202,203; A0,B0,A1,C0,B1 | Exact runtime44 and bidirectional owners for one shared storage table and two chunks; all scored metrics/ratios unknown | red-shared-semantic-storage, product-fast/safe; high scoped confidence | Linker synthesized package/symbol from table placement and required one table per package | Explicit ID rows and ID-to-storage/local/physical map; exact coverage, bounds and duplicate checks | Implemented, reviewed and verified | Correct shared/cross-chunk identity; numeric improvement unknown | Shared and split storage pass; missing/duplicate/foreign rows reject | Compiler still emits aggregate physical-index metadata; arbitrary deferred source chunks not yet supported |
| Split storage with different checked type-word graphs; function-value and direct references to B1 | Final target signature and canonical reference words equal; runtime44 and optimized runtime44; metrics/ratios unknown | red-storage-signature-canonical, product-fast/safe; high scoped confidence | Reference words remained in a target-local graph; shared package views bypassed signature equality | Authenticate local word before relocation; publish final word; exact mapped units share one program | Implemented and reviewed | Correct canonical call capabilities; speed/CPU/memory unknown | Domain mismatch red repaired; every tested unit owns the same final program | Wider parameter/result/async storage-domain combinations and deferred provider reuse |
| VJLK6 function-owner transport | Versions1..5, malformed rows/primary/counts reject; current codec/optimized and allocation/concurrency cases pass; ratios unknown | product-fast/safe and scoped C++ review | Local/global reference-word meaning depended on owner path and encoder selector | One final-graph word contract; retire local-unit creation and signature selector | Implemented and verified | Unambiguous rejection and restoration; performance unknown | Current strict owner and mapped-view gates pass | VPO4 still duplicates local tables; owner-restore selector and source-owner retirement remain pending |
| Ten generic/concrete workloads; genericPackageOwner app/blue/red1.0.0 |20 validated source runs,10 artifact runs,10 AOT runs; uninstantiated generic value rejects; exact17 source bindings; metrics/ratios unknown | generic-oracle plus pinned current producer and fixture bytes; high scoped confidence | New link/unit/owner contract must preserve executable roots and provenance | Same ordinary product commands with exact outputs, lane traces and declaration oracle | Verified | Preserve semantics; numerical improvement unknown | Covered source/repeat/artifact/AOT gate passes | Actual runtime semantic package IDs/global IDs and full application replacement gate |
| semanticFunctionOwner app/blue/red1.0.0; installed std package |17-binding source/repeat/artifact/AOT regression and compiler/product/identity/invalidation gates pass; metrics/ratios unknown | monomorphic-oracle, compiler-owner, product-owner, identity-oracle, invalidation, installed-package hashes; high scoped confidence | Transport/producer changes require rebuilt current package evidence | Guarded ordinary build and exact producer/source/package acquisition | Verified | Correct current artifact admission and invalidation; speed unknown | Covered gates pass | Full Express/Blog correctness, lifecycle, source-cold/artifact startup and all scored metrics |

The `IR_TYPE_BOOL` fixture compilation failure is retained but excluded from root-
cause acceptance. The corrected red uses the valid I1 graph and fails after successful
link/publication because its reference word differs from the final target word.
Final product suites and ordinary acquisition use VJLK6. Intermediate VJLK5 successes
are retained as historical step evidence. Static analyzers were not run and are not
reported as passing. 1,625 project implementation/build inputs, current producer and
installed package bytes are copied and authenticated independently of build caches;
vendor/toolchain reconstruction is a separate evidence boundary. No products were
removed and no raw failures were discarded.

Next confirmed owner defect: `PackageSource` retains one semantic package per source
table; deferred lookup, pool/type relocation and artifact VPO4 restoration still use
that placement assumption. Replace it with explicit immutable storage layout and
physical storage/local-slot lookup, then consume the sealed semantic function catalog
in ordinary compiler metadata and use one canonical artifact source. These are
migration steps, not permanent adapters or completed replacement claims. Global IDs,
exact external exports and the full Express/Blog gate remain open. Source-cold,
artifact, baseline, promoted, optional AOT and steady-state measurements remain
separate and unknown; ready time, first valid response, throughput,p95,CPU,memory and
every Node ratio are unknown. Full goal remains active. The `.env` work does not
redirect the mainline, and rooted cursor fallback remains the execution contract.


## Retained storage, canonical artifact and actual semantic runtime IDs (2026-10-15)

Evidence: `docs/plan/evidence/retained-storage-20261015T014350Z`.
Producer SHA-256: `dba1b3c0d7eedb4cb7f953429ca303ff7750657c01c7577d3ddc278773dac18b`.
Previous goal turn was progress: explicit storage inputs, canonical package views,
VJLK6 and scoped ordinary acquisition. This turn replaces retained `PackageSource`
with immutable storage layout/lifetime/fingerprint records and locked placement
facts. Ordinary compiler metadata now consumes the sealed semantic function catalog.
Source and dependency artifacts use the same canonical checked table; VSO1 replaces
VPO4 local table copies, owner-restore selection and identity-only owner decoding.
The outer artifact version15 shares its format definition with semantic-pack header
validation; runtime owner rows remain strict VJLK6. Prior producer/package results
are historical after these changes. All compared runs in this acquisition use the
same current producer and pinned inputs. No commit, push or Node comparison ran.

| Workload and package identity | Current values and Node ratios | Evidence and confidence | Confirmed bottleneck/root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Five bodies/three logical packages; one retained shared source | Exact runtime44,optimized44,local slot4 for semantic B1; sealed layout reassignment rejects; metrics/ratios unknown | red-shared-retained,product-fast-roots,product-safe; high scoped confidence | Source publication required one source table per semantic package; deferred work used owner.symbol and package order as addresses | Mandatory ordered layout and bounded physical storage lookup for body,type,pool,lexical and external-token work | Implemented and reviewed | Correct semantic/storage independence; numerical improvement unknown | Covered retained/shared/optimized/malformed gates pass | Arbitrary nested lazy source storage and optimized deferred provider reuse remain unverified |
| Concurrent source publication and private pool growth |32 publication races append a real private String; frozen later-storage literal base matches linked pool; all scored metrics/ratios unknown | product-fast-roots/product-safe and C++ review; high scoped confidence | Pool sizes were read after input publication locks were released, allowing races and mismatched frozen offsets | Stage resource/function bases in the exact locked link snapshot; private commit consumes immutable facts; raw table entry cannot inject retained owners | Implemented,reviewed and verified | Atomic placement and race avoidance; performance unknown | Covered held-view,reverse-order,pool-growth,allocation and publication cases pass | Wider capture growth and nested generation/provider combinations |
| Version15/VSO1 canonical artifact; installed std package | One40byte storage proof; exact101 source/AOT;80 short proofs and retired/mutated formats reject; actual dense-root diagnostics reject missing value/local roots; ratios unknown | product-fast-roots/product-safe,product-build-final,installed-package bytes; high scoped confidence | VPO4 duplicated local bodies/facts and restored another owner path; frontend hard-coded a retired envelope version | Encode bodies/facts once; domain-separated SHA proof; one decode/restore path; shared format version with semantic pack | Implemented and verified | Remove duplicated transport/restore work; startup/CPU/memory improvement unknown | Covered strict proof,version,reserved-section,authentic malformed-root and ordinary install gates pass | Artifact size/time acceptance and full real application/lifecycle coverage |
| semanticFunctionOwner app/blue/red1.0.0; exact digests in package-identities.json |17 exact declaration/instance/lambda/initializer runtime owners on source,repeat,artifact,AOT; validated marker; metrics/ratios unknown | monomorphic-oracle current trace and acceptance; high scoped confidence | Compiler discarded semantic package IDs in favor of aggregate package/physical index | Checked semantic catalog owns function identities; frozen runtime descriptors report exact IDs and independent whole-runtime count | Implemented on ordinary product path and verified | Correct cross-package frame/call identity; speed unknown | Exact source-to-runtime17-row gate passes in all four lanes | Global variable logical IDs,exact external export selection and full language/application gate |
| Ten generic/concrete workloads including genericPackageOwner app/blue/red1.0.0 |20 validated source runs,10 artifact runs,10 AOT runs; exact17 generic runtime owners on four lanes; uninstantiated value rejects; ratios unknown | generic-oracle,pinned fixtures/producer and Python review; high scoped confidence | Declaration provenance alone could pass while runtime owners were aggregated; tuple shape and missing-tail oracle gaps needed repair | Keep declaration/offset checks; require raw semantic digests,complete runtime count,dense slots,unique logical IDs and exact owner triples | Verified | Stronger semantic execution evidence; quantitative improvement unknown | Covered generic/source/artifact/AOT and independently corrupted oracle cases pass | Generic methods,wider inputs and full Express/Blog semantics |
| Compiler/product owner,package identity and invalidation | Covered gates pass for current producer and installed package; all performance values/Node ratios unknown | compiler-owner,product-owner,identity-oracle,invalidation; high scoped confidence | Producer/schema/package migration must invalidate and restore through the owning boundary | Guarded current build plus exact ordinary commands,inputs,trace lanes and package digests | Verified | Preserve admission/freshness; speed unknown | Covered gates pass | Full replacement gate,source-cold/artifact startup and throughput/p95/CPU/memory acceptance |

C++ review found and verified the locked-base repair and required restoration of
independently authenticated missing-root negatives. Python review found and verified
the generic tuple contract plus count/unique-identity oracle repairs; synthetic
corruptions now reject missing tails/counts,duplicates,negative/overflowing symbols
and malformed digests. Static analyzers were not run and are not claimed as passing.
Intermediate build failures and diagnostics remain archived; they are not measured
startup or completed acquisition. The failed semantic-pack build exposed a real
hard-coded format version and passed after the shared format contract was installed.
1,627 current project implementation/build/acceptance inputs, current producer,
installed packages,fixture sources and traces are copied and authenticated apart
from generated storage. No performance output was removed.

The full goal remains active. The actual ordinary function owner gap is repaired
for these checked workloads; that does not establish the full language or application
contract. Next work must reproduce and replace remaining owner assumptions at their
boundary: nested lazy storage/provider reuse,global logical identity and external
semantic export binding (the compiler still selects exported slots through qualified/
plain names). Retained compilation inputs are lifetimes,not a second scheduler/value
runtime. Fully materialized artifacts retain no compiler/local-owner copies. The
five-tier performance and real Express/Blog replacement gates remain incomplete.
Source-cold,artifact,baseline,promoted,optional AOT and steady-state measurements are
separate and unknown. Ready time,first validated response,throughput,p95,CPU,memory
and every Node ratio remain unknown. No new Node comparison is permitted yet.


## Frozen type relocation checkpoint (2026-10-15)

The main runtime work continues independently of shared `.env` support, honoring
response annotation 1: retain rooted native-to-typed-slot cursor fallback and do
not add a whole-function eligibility cache. Two external-name collision probes in
`evidence/external-binding-20261015T021648Z/` produced correct outputs; their `red`
file labels do not mean a defect was reproduced. Exact external export selection
remains unverified beyond the existing oracles.

The next confirmed redundant operation was component-local reconstruction of all
retained type graphs on first linked deferred activation. Publication now retains
the closure linker's actual raw-node maps in the checked source generation;
optimized publication shares them. Components no longer own a remap cache, mutex,
failure state or second graph link. The pre-implementation design and current
acquisition state are in `evidence/frozen-type-relocations-20261015T022344Z/`.

| Workload/package identity | Current values / Node ratios | Evidence and confidence | Bottleneck / root cause | Design | Implementation | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Interleaved retained storage, mixed type graph orders; source identities captured in cohort | All performance values and ratios unknown | Source attribution; maintained ReleaseFast and ReleaseSafe regressions; scoped C++ review | Full type graph linked once at publication and again by each component | Freeze actual linker maps with source generation; immutable runtime borrowing | Implemented; no second graph reconstruction | Removes one complete graph reconstruction per linked component's first deferred activation; elapsed benefit unknown | Both configurations and current-producer generic/monomorphic source/artifact/AOT, compiler-owner, product-owner, identity and invalidation checks passed | Nested lazy storage owner traversal, global logical identities, exact external binding, full HTTP/Blog and performance gates |

The first new C++ oracle incorrectly assumed cross-input primitive node
deduplication and failed. The corrected oracle validates each input's actual node
kind and mapped child edges. Both raw runs are retained. No Node.js comparison or
performance acceptance is claimed; the overall goal remains active.


## Nested compiler storage checkpoint (2026-10-15)

Previous goal turn: progress. The frozen type-map change was implemented and passed
current-producer checks; its performance values remain unknown. This turn used the
current worktree and producer as its baseline and continued the runtime mainline
independently of `.env` work and response annotation 1.

A real CheckedSourceOwner fixture reproduced two linked lazy levels failing with
`deferred body has no source-owned lowering context`. Publication now normalizes
compiler provenance into leaves, composes locked placement/type maps, and retains
original input lifetimes until all borrowed lock/table/row use ends. The resulting
runtime still uses one location lookup and one body registry per source generation.

Strengthened, initially failing checks exposed missing FUNCTION_ID target rebasing,
unmapped private capture types, callback-dependent bases on completed compiler jobs,
and omitted aggregate layout/type-field relocation. They are repaired at their
owning relocation/publication boundaries. Eager and deferred body type/layout
relocation share one helper; layout reverse lookup belongs to the existing frozen
layout plan. Final ReleaseFast passed the complete maintained suite, including
801 allocation failures and eight proven live-pool materialization/publication races.
The earlier expanded green reused already-materialized bodies; it is explicitly
limited historical evidence, not race acceptance.

| Workload/package identity | Current values / Node ratios | Evidence and confidence | Bottleneck / root cause | Design decision | Implementation | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Real compiler-owned nested source; explicit fixture logical IDs 231-234; canonical input/binary identities in cohort | Startup, first response, throughput, p95, CPU, memory and all ratios unknown | `evidence/nested-lowering-storage-20261015T023217Z/`; reproduced compiler/runtime failures, scoped C++ review, final ReleaseFast green | Intermediate compiler owner chain; inconsistent deferred storage/type/layout relocation and cached-job publication state | Normalize provenance once at checked link publication; share complete eager/deferred remapping; immutable bounded layout reverse lookup | Implemented; ordinary flat provenance uses existing staging; no recursive runtime or adapter | Correct nested/retried activation; O(1) layout reverse lookup replaces graph scan; elapsed improvement unknown | Final ReleaseFast/ReleaseSafe, normal product build and current generic/monomorphic source/artifact/AOT, compiler-owner, product-owner, identity and invalidation checks passed; C++ review has no remaining scoped findings | Complete replacement gate, HTTP/Blog, logical globals, exact external export binding, promotion/fallback lifecycle breadth, quantitative equivalent evidence |

All raw failures, corrected test assumptions and source copies are retained. This
checkpoint does not complete the overall goal and does not authorize Node.js
comparisons. Rooted native fallback still resumes the existing typed-slot cursor.


## Ordinary service correctness checkpoint (2026-10-15)

Mainline execution remains independent of `.env` integration and preserves the
rooted native-to-typed-slot cursor fallback requested in response annotation 1.
The current producer executes the actual Express-shaped service and complete Blog
migration/API/worker through ordinary product commands. A missing successful JSON
Content-Type was reproduced and repaired at the HTTP consumer; no alternate runtime
or benchmark execution selector was added.

| Workload/package identity | Current values / Node ratios | Evidence and confidence | Confirmed bottleneck / root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Express-shaped actual HTTP entry and vjblog 1.0.0 migration/API/worker; producer SHA 1ef30de835b7618cf42c86f5c526862786cecd6cea9bad2c9919e376d59672ea; 3,816 frozen input identities, eight artifact hashes | Ready/first response, throughput, p95, CPU, memory and all Node ratios unknown | `evidence/real-product-correctness-20261015T025740Z/gate-final-v3/`; actual status/body/header/database/file/worker/exit evidence, scoped Python review | Missing JSON media headers; status-only or weak authentication/media oracles could hide incorrect effects; runtime cost attribution still unknown | Validate before counting; bind returned identities to actual effects; separate source/program/AOT provenance and immutable acquisition identities | Implemented real-service harness, consumer header repair, seven negative-oracle tests; no new runtime owner | Prevents false acceptance and exposes real product failures; elapsed performance improvement unknown | Each lane: Express 8 and Blog 69 validated responses; all 20 process exits clean; AOT native image/execution observed; input/artifact stability verified | Complete equivalent inputs/errors, blocked-effect request cancellation, five-tier service coverage/invalidation and quantitative acceptance |

The invalid `--emit aot` acquisition failed at the CLI, not in AOT execution; the
correct ordinary command is `build --emit program --aot`. Raw failed acquisitions
are retained. No Node process or new performance comparison ran. The overall goal
remains active; passing this scoped gate does not permit Node.js comparisons.


## Blocked HTTP cancellation checkpoint (2026-10-15)

Previous goal turn: progress (real source/program/AOT service evidence and stricter
oracles). This turn reproduced cancellation under an external lock in the actual
Blog API. BEGIN IMMEDIATE blocked transaction control rather than yielding the
required parked-query observation; BEGIN EXCLUSIVE in the actual rollback-journal
database established that boundary. Early response/EOF and terminal-before-reset
false positives are rejected. The cancelled request counts as zero responses.

| Workload/package identity | Current values / Node ratios | Evidence and confidence | Confirmed bottleneck / root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|---|
| Actual vjblog 1.0.0 authenticated create under external SQLite exclusive lock; current producer e3fc9b299bbe17175a77b1580e8e8b008f132a2cf23254426737fd8f80e7d6da | All performance values and ratios unknown | `evidence/service-cancellation-20261015T031855Z/`; actual parked job and HTTP abort traces; immutable 3,816-input identity check; scoped C++/Python review | Synchronous router root cancellation incorrectly required async producer; after repair, execution cancellation still does not reach native database effect ownership | Preserve admitted sync/async root distinction; retire actual frames without fabricating producer; diagnose first parked native job and actual HTTP abort using existing trace | Root cancellation repair and unconditional database suite checks implemented; native propagation remains unimplemented | Prevents whole-service failure on disconnect; performance improvement unknown | ReleaseFast maintained database/product checks passed; actual process now exits cleanly after probe, but strict source cancellation gate still fails for missing native cancellation | Execution-owned host effect/attached-child propagation, borrowed/shared Task policy, program/AOT cancellation, remaining full replacement and quantitative gates |

The prior service cohort is now historical because the producer and workload gate
changed. Rooted native fallback still uses the existing typed-slot cursor; `.env`
work did not select or change the runtime path. No new Node comparison ran. Next
work targets the confirmed missing propagation owner; do not cancel unrelated
requests or replace the failing gate with a narrower health-only observation.


ReleaseSafe product checks passed, while ReleaseSafe database checks remain failed:
the WAL storage profile snapshot reports `delete` (FULL synchronization remains 2).
The root cause is not yet attributed. `database-safe-v2.stderr` retains the concrete
mismatch; this is an additional acceptance gap, not evidence of a completed gate.


The final-goal condition count and its scope are recorded in
[vj-final-goal-audit-2026-10-15.md](vj-final-goal-audit-2026-10-15.md).
This replaces qualitative proximity-to-completion claims with explicit accepted,
failed and unproven conditions; it is not an effort percentage.


## Fixed quantitative indicator baseline

The user requested quantitative development indicators with explicit decision
rules. [Contract v1](metrics/README.md) defines G/R/I/C/B/P with fixed populations
and noncompensating RED/GRAY/AMBER/GREEN conditions. The initial generated snapshot
is [vj-progress-2026-10-15.json](metrics/vj-progress-2026-10-15.json). It does not
estimate a completion percentage or convert tests into remaining effort.


## Execution cancellation checkpoint — 2026-10-17

| Workload / package | Current values and Node ratios | Evidence / confidence | Confirmed root cause | Design and status | Expected improvement | Acceptance and remaining gap |
|---|---|---|---|---|---|---|
| Ordinary Express and Blog migration/API/worker; exact identities in acquisition | 237 validated responses across source/program/AOT; C 3→12 passed; B 2→1; all six performance values and Node ratios unknown | `evidence/execution-cancellation-scope-20261016T223918Z/`; current producer and 3,816 stable observed input identities; scoped tests and real process observations | Scheduler root cancellation lacked Task-creation-to-native ownership; native conversion could also publish success after scope cancellation | Shared execution provenance in Task store, inherited scheduler scopes, existing native acknowledgement owners, terminal cancellation guard; implemented and scoped-reviewed | Cancel abandoned work and release retained resources correctly; speed and memory improvement unknown | Fast product/database pass; Safe product pass, database fails WAL profile. Three application lanes pass scoped gates. Full lifecycle, owner retirement, package/tier coverage and performance remain unproven. |

The native cancellation blocker meets its existing closure criteria. G remains
1 passed / 1 failed / 6 unproven; R remains 3/4; I remains 4/4; C is now 12/12;
B is now 1; P remains 0 accepted / 6 unknown. These are fixed indicator changes,
not a development completion percentage. See the dated
[final audit](vj-final-goal-audit-2026-10-17.md) and
[generated snapshot](metrics/vj-progress-2026-10-17.json).

The next confirmed defect is ReleaseSafe database WAL profile mismatch. Preserve
its failing evidence and attribute the owning setup/build/storage boundary before
changing it. No Node comparison is allowed before full replacement correctness.


## Host linker qualification checkpoint — 2026-10-17

| Workload / package | Current values and Node ratios | Evidence / confidence | Confirmed root cause | Design and status | Expected improvement | Acceptance and remaining gap |
|---|---|---|---|---|---|---|
| Ordinary Express / Blog migration/API/worker, current checked source/program/AOT; exact identities retained | R 3→4 passed, B 1→0 known open, C 12/12 unchanged; 237 validated responses; all performance values and ratios unknown | `evidence/safe-wal-attribution-20261016T225244Z/`; new producer 5753defe…, 3,820 stable input identities; direct debugger, cross-unit, maintained suite and process evidence | Zig Mach-O weak binding drops interior-pointer addends and loads rollback policy for WAL | Shared guarded C/C++ recipe, LLVM Darwin archive owner and native SDK Clang/ld executable owner; implemented, scoped reviewed and qualified for current native host | Correct loaded address and storage semantics; speed/memory benefit unknown | Fast/Safe product/database all pass; ordinary three-lane service gates pass. Registered blockers close. Complete owner retirement, package/tier coverage, lifecycle, quantitative performance and sanitizer qualification remain unproven. |

The current signal is GRAY, not final acceptance. G is 1 passed / 7 unproven;
R 4/4; I 4/4; C 12/12; B 0 known open; P 0 accepted / 6 unknown. The previous dated
snapshot is retained and hash-bound for automatic engineering-state deltas. See
[the new audit](vj-final-goal-audit-2026-10-17-host-link.md) and
[current snapshot](metrics/vj-progress-2026-10-17-host-link.json).

The next work must establish missing replacement correctness at the production
owner/package/tier/lifecycle boundaries before any Node comparison. Zero registered
blockers is not an exhaustive defect inventory or a completion percentage.


## 2026-10-17 GC coverage and cancellation requalification

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| Same installed CLI SHA 5753defe; checked identity/caller root fixture; Express/Blog manifests captured per acquisition | New GC cases 4/4 Safe and 4/4 Fast; current service acquisition 237 validated responses; G 1 passed / 1 failed observation / 6 unproven; R4 I4 C12; B1 reopened; P6 unknown; all Node ratios unknown | lifecycle-qualification-20261016T231537Z; exact assertions, guarded exits, frozen GC source; earlier failed service acquisition retained | GC native branch used an undefined historical macro and stale API; caller was not exercised. Separately, one service reset lacked HTTP abort/native-cancel acknowledgement; cause unknown | Test now binds the unified tier owner and asserts actual native entry, returned handles and reclamation. Cancellation closure revoked despite later passes | Stronger correctness evidence; no claimed runtime speed or memory improvement | Scoped GC checks pass; full lifecycle gate fails its unresolved observation. Overall RED | Attribute/reset failure under controlled conditions, full five-tier GC and safepoints, logical global/export binding, all final equivalent performance evidence |

No production runtime implementation changed at this checkpoint. Product/database R
results retain their original producer/evidence paths. Initial wide lifecycle build
changed source during acquisition and is diagnostic; stable final GC runs authenticate
the final test bytes. A first new caller fixture failed because the lazy direct site
needed its explicit admitted target; the corrected fixture follows product scheduling.
The typed caller must collect with its managed child active and returned. Native
borrowed-call machine safepoints remain outside this proof. The first service gate
failed during broad compilation; two later acquisitions passed, which does not
attribute load as the cause or justify closing the reopened cancellation blocker.
Next root-cause priority is that missing reset acknowledgement. No Node comparison ran.


## 2026-10-17 cancellation probe lifetime

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| New CLI SHA 0c56158e; current Express/Blog manifests and source/program/AOT identities captured | Fresh R4/I4/C12; 237 validated responses; two new regression test cases; 17 oracle/reader tests pass; B1 and P6 unknown unchanged; all Node ratios unknown | http-reset-attribution-20261016T232918Z; exact terminal IDs and before-reset witness; historical original lacks timing witness | A historical parked event does not prove pending lifetime at reset; 200ms observer preemption reproduces missing-abort while HTTP500 already exists. Exact original cause remains unknown | Added opt-in response-publication/abort-entry observations and strict reset bounds. Expired probes remain nonpassing with unknown cancellation nodes; no runtime behavior or deadline change | More accurate correctness qualification and actionable lifecycle attribution; runtime performance benefit unknown | Controlled negative correctly rejected; fresh Fast/Safe product/database and three-lane service gates pass. Full goal remains RED | Original observation attribution, full five-tier lifecycle, semantic global/export identity, owner retirement and equivalent performance acceptance |

The old producer's six ordinary and six CPU-contention source rounds are diagnostic
history. Passing repeats do not erase the original failure. The new producer's
240 admitted HTTP requests have disjoint terminal coverage: 237 response publications
and three abort acknowledgements. These are lifecycle observations, not performance
or reliability measurements. Response publication includes errors and is separate
from the external 237-response validator. The original missing-reset observation
remains registered because its exact pending lifetime cannot be reconstructed.


## 2026-10-17 asynchronous database execution owner

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| Ordinary CLI SHA 19073ca2; current Express/Blog manifests and source/program/AOT identities retained per acquisition | Async query paths 2 to 1; fresh R4/I4/C12; 240 validated responses; G 1 passed / 1 failed / 6 unproven; B1; P6 and all Node ratios unknown | async-database-owner-20261016T234302Z; exact old-branch failure, final Fast/Safe exits, source hashes and external validation; high confidence within scope | Task-returning queries executed inline on the scheduler under a request-count policy; read-only SQL gives no bounded-work guarantee. Historical reset cause remains unknown | Removed obsolete inline branch/policy; all async queries use existing native worker and owner drain. Implemented and reviewed | Removes hidden scheduler SQL execution; numerical latency/throughput/CPU/memory benefit unknown; tiny reads may incur queue overhead | Stable Fast/Safe product/database and three ordinary service lanes pass; independent HTTP response before lock release validated per lane. Full goal RED | Original reset attribution, full lifecycle/five-tier/package/retirement gates and equivalent quantitative performance |

The new workload adds one correctness request per lane; 237 to 240 is coverage,
not throughput improvement. Explicit queryDatabaseSync keeps its public contract.
No new queue, thread, fallback, artifact format or environment-variable behavior
was introduced. Fixed v1 evidence-state deltas are zero.


## 2026-10-17 physical SQLite query cancellation

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| CLI SHA 9f9a0c73; current Express/Blog manifests and three lane identities archived; finite active-query correctness fixture | Old query runs all 1000000 callbacks after cancel; final Fast/Safe stop at 52 each and recover exact42; R4 I4 C12; 240 validated responses; G/B/P unchanged; Node ratios unknown | docs/plan/evidence/active-query-cancellation-20261016T235520Z; exact physical-entry barrier, old failure, final source hashes, guarded exits and external response validators; high scoped confidence | Job cancellation did not reach active sqlite3_step; worker join could wait for full query completion | Shared detached atomic token, worker precheck and connection-scoped progress callback; shutdown requests tokens before join. Implemented and reviewed | Physical query termination now proven; no numeric performance or universal latency estimate | Final Fast/Safe product/database and ordinary source/program/AOT pass; overall RED | Active-write/transaction and active-query shutdown gates, native waits/extensions, original HTTP reset attribution, full architecture/lifecycle/performance |


## 2026-10-17 active write and shutdown qualification

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| Same CLI SHA9f9a0c73 and runtime source; new maintained native database fixtures; current Express/Blog identities captured | Four new lifecycle cases per Fast/Safe; write callback41 each, rollback count2 sum50 no1/9; shutdown query59/write45 callbacks, native pool closed and exclusive lock recovered, retained count1 sum7; fresh R4 I4 C12 and240 responses; all Node ratios unknown | docs/plan/evidence/active-write-cancellation-20261017T000347Z; physical barrier, nonterminating SQL, direct native status, exact data and independent reopen; high scoped confidence | Prior active-read proof omitted writing, queued commit, retirement under GC and shutdown during physical execution. First new fixture failed due missing managed DB root, not runtime failure | Added live execute/RETURNING transaction cancellation and query/write ordinary service-close fixtures; corrected fixture roots; runtime unchanged, reviewed | Stronger correctness and agent repair evidence; numeric runtime performance improvement unknown | Final Fast/Safe and fresh three-lane services pass. G/B/P unchanged, overall RED | Original reset attribution; ordinary-owner retirement and five coordinated tier audit; full HTTP/process lifecycle and equivalent performance |


## 2026-10-17 source authority and tier reachability audit

| Workload/package identity | Values and Node ratios | Evidence/confidence | Confirmed root/gap | Decision/status | Expected improvement | Acceptance | Remaining gap |
|---|---|---|---|---|---|---|---|
| New CLI SHA676b990f; source17/29 revisions and explicit/adjacent package identities; current Express/Blog inputs | Obsolete application selector reads2 to0; new CLI10 cases pass; fresh R4 I4 C12 and240 responses; one-shot4096 helper probe has0 native runs; G1 passed/2 failed/5 unproven; B2; P6 and all Node ratios unknown | docs/plan/evidence/source-package-authority-20261017T001153Z; exact wrong-output red and current-output green, checked identities, guarded exits, trace/cost counters; high within each scope | Same-entry old executable replaced current source, and compiler treated it as dependency. Separately promotion starts only after first sync entry returns | Removed two selector owners/override branch; kept explicit/adjacent checked paths. Durable failure-preserving gate implemented/reviewed. Sync promotion registered open | Correct source authority and fewer admission paths; numerical performance benefit unknown | Fast/Safe and services pass scoped gates; overall RED with newly confirmed blocker | Ordinary single-root promotion/backedge eligibility; full owner/tier/lifecycle/identity acceptance and equivalent performance |
