# New C++ Engine Production Acceptance Matrix

Date: 2026-10-05
Updated: 2026-10-08. Status: Current primary matrix below; dated acquisition notes retain their own generations. Full production acceptance remains incomplete.

## Authority and scope

The goal is ordinary `vj run app.vj` correctness, stable Node-scale performance, and reproducible clean installation on a declared supported platform set. C++ remains the implementation track. Rust fallback is closed. Standard-library redesign requires a measured owning-boundary reason.

The default native-baseline product is the first production owner to qualify. A change to shared compiler/runtime ownership must rerun applicable gates across all five C++ flags. This does not substitute a passing component executable for ordinary product acceptance.

## Baseline evidence and new limitations

The previous capture includes twenty cohorts, 400 application processes and 13.2 million validated responses. It used a two-published-post fixture, three read routes and authenticated category edits. The scored timings and identity records are retained unchanged. Its output-qualified healthy-fixture results do not establish this larger matrix.

Source inspection found that the captured VJ health performs a schema-presence statement followed conditionally by a count statement, while the captured Node control combines both into one statement. Both compute the required aggregates in the healthy fixed fixture, but statement boundaries, locking and worker trips differ. An isolated post-readiness `DROP TABLE users` test returned HTTP 500 on both sides with different payloads. The 2026-10-06 control revision resolves that contract defect using separately awaited schema/count phases and retains Node per-connection prepared-statement reuse. Ordinary staged VJ source, Node synchronous and Node two-worker products now pass all five post-readiness missing-table faults with matching status, normalized payloads and required headers. The old CPU ratio still belongs to the old control generation and is not an isolated engine differential. Concurrent-write behavior remains unqualified.

Post-list inspection confirms both implementations use `COUNT(*) OVER()`, a fallback count for an empty requested page above one, and a clamped-page requery. Their column projection order differs for result representation; no additional SQL-work discrepancy is established there. The initial suggestion of a post-count strategy mismatch is withdrawn.

`std.task.close` releases terminal task handles. Its documented scope ownership for active tasks does not establish a cancellable scope in the current scheduler: the implemented scheduler cancellation API cancels the whole scheduler, while HTTP abort only detaches delivery. Component cancellation tests do not prove a public request/task cancellation trigger or production contract.

## Fixed dataset and workload contract

Dataset D14K/v1 now contains 10,000 published, 2,500 draft, 1,000 already-due scheduled and 1,000 future-scheduled posts; 500 users; 200 categories; 200 tags; 1,000 media rows; 200 pages; four deterministic distinct tag edges per post; two approved and one pending comment per published post. Two independent final generations have identical database/model/oracle/schema manifests. Explicit 2024 date buckets and year-9999 future scheduling fix visibility and ordering ties within the declared clock interval. Media admission covers metadata joins, not asset content delivery. See [the dataset contract](../design/vj-d14k-dataset-contract-2026-10-06.md) and [retained admission](evidence/cpp-d14k-admission-20261006T143658Z/README.md) (unavailable).

Use concurrency 1, 16 and 64 for reads and separately specified mixed read/write scenarios. Database durability and source identity remain matched. Source and artifact startup are separate; source-cold means fresh process and empty language artifact caches, not a cold OS page cache. Response status, content, required headers and persistent state must pass before a request counts.

## Acceptance matrix

| ID | Area | Scope | Required observable contract | Current status |
|---|---|---|---|---|
| S01 | Static graph rejection before effects | Native source CLI | Imported unused function has a name/type error; exit nonzero, diagnostic names imported source, forbidden effect absent | The shared-declaration native-baseline binary passes 121 semantic commands. Broader current-generation static/import rejection and effect-order evidence still require explicit qualification; no earlier installation result is automatically transferred. |
| S02 | Source/artifact agreement | Native source and public checked artifact | Same valid app payloads, errors, source locations and necessary teardown; mismatched producer/invalid artifact rejected before effects | The shared-declaration binary passes 121 semantic commands. The current snapshot-search application passes 1,116 source/artifact/Node responses and 32 write/fault cases. Broader invalid/mismatched artifact and source-diagnostic coverage remains pending. |
| R01 | Large public reads | D14K blog; concurrency 1/16/64 | Metadata, pages, search, archive, post detail, joins, pagination overflow and duplicate/invalid query parameters match literal independent oracle | Current snapshot-search source/artifact and both Node controls validate 1,116 responses for 31 cases at client worker limits 1/16/64. This is correctness admission, not achieved concurrency. Wider malformed/wildcard coverage and installed current-application qualification remain pending. |
| W01 | Full post lifecycle | D14K isolated copies | Authenticate, create draft, edit, publish/schedule, read back, delete/unpublish; validate database and related joins before/after graceful shutdown | Current snapshot-search application passes 32 selected lifecycle/fault/busy/concurrent-writer cases across four lanes. The expanded mixed collector passes 19 regression tests and a four-lane unscored protocol acquisition (84 responses/four lifecycles/24 revisions per lane); the new fair-writer binary passes the fixed four-writer/twelve-reader ten-round workload across all four lanes (560,000 responses, 16,000 lifecycles and 96,000 revisions), including persistence, retirement and independent replay. Mixed-write performance remains unqualified because 16 write-p95 comparisons fail. Earlier PATCH failures remain historical evidence. Other business mutations and current-application installation remain pending. |
| W02 | Transactions and concurrent writers | D14K; two writers and readers | Unique constraints, rollback, visibility, busy/timeout and conflicting updates match explicit contract; no partial committed business update | Current generation passes selected post rollback/busy/concurrent-writer gates and four-lane HTTP search consistency with 40 status writes and 401 searches per lane plus deterministic controls. Request interval overlap does not establish overlapping SQL transactions. Uniqueness races and cancellation remain open. |
| E01 | HTTP and storage failures | Fault-isolated D14K copies | Malformed input, absent entity, authorization failure, missing schema, busy database, permission failure produce specified status/body/headers and cleanup | Current selected post error/busy/rollback cases pass in source/artifact and both Node modes. Missing-table health findings retain earlier generation identities. Current wider schema, permission and error/teardown contracts remain open. |
| T01 | Cancellation and resource lifecycle | Ordinary source; inflight DB/FS/HTTP work | SIGTERM and owning-scope termination reject/drain work according to explicit policy; joined workers, no surviving product child, closed DB/files; terminal task close is not active cancellation | Scheduler session-root cancellation and selected components are integrated, but no public per-request/scope cancellation exists. Current selected HTTP processes exit gracefully. Signal installation/drain remains HTTP-dependent; non-HTTP root shutdown, native/compiled cooperative boundaries and full lifecycle acceptance remain incomplete. |
| P01 | Clean staged installation | Relocated native macOS package | Fresh content root; declared runtime dependencies inside bundle or system; ordinary source/artifact app works without source-build/library search paths; original producer unchanged | The exact shared-declaration engine passed archived/extracted and repository-content-denied installation gates for the prior application generation (1,116 reads and 32 post cases). Metadata access remained allowed. The newer snapshot-search application has not yet passed installation or installed timing. |
| P02 | Supported platform qualification | Declared supported target matrix | Each claimed platform passes its own build, install, semantic/lifecycle and representative app gates; unsupported targets labelled unqualified | Only the recorded native macOS ARM64 scope has build and selected installed correctness evidence. Other platforms are unqualified; no broad supported-platform completion is claimed. |
| Q01 | Expanded equivalent performance | S01/S02/R01/W01/W02 admitted workloads | Ten alternating pairs; readiness and first valid response, throughput, p95, CPU per valid response and RSS; every retained time/resource ratio <=2, throughput >=0.5 | Current snapshot-search source reads at concurrency 1 pass ten rounds, 248,000 responses and 200 per-round Node floors across two same-generation VJ replicas. Current concurrency-16 acquisition completed 248,000 valid responses and identity/retirement gates, but only 195/200 per-round floors passed: four startup comparisons and one p95 comparison failed. Its stable performance is not qualified. The new fair-writer mixed source/artifact ten-round acquisition passes correctness but fails 16 write-p95 comparisons against Node synchronous; other selected mixed metric floors pass for that exact scope. Standalone concurrency 64, current-engine read requalification, installed timing and independently observable listener readiness remain open. |
| A01 | Work and CPU attribution | Same admitted route mix; VJ and Node profiles | SQL/transaction/lifecycle work audited; CPU samples normalized to same request intervals; unknown/unwound samples retained; overlapping inclusive regions not summed | Earlier matched D14K profiles identify SQLite allocation-statistics contention under their own generation. Current search-route diagnostic attributes substantial CPU to SQLite stepping; the revised single-statement application is separately measured. Historical 1.402–1.487 small-read attribution, startup/write profiles and complete cross-layer attribution remain open. |

## Current evidence bindings

- [Exact shared-declaration engine and semantic gates](evidence/cpp-shared-declaration-product-20261008T034306Z/README.md) (unavailable).
- Current snapshot-search application/control correctness: `evidence/cpp-search-snapshot-product-gates-v2-20261008T053424Z/reads/summary.json` and its write receipts.
- [Current source-read concurrency-1 performance](evidence/cpp-search-snapshot-d14k-c1-score-20261008T053613Z/README.md) (unavailable); higher concurrency is a separate acquisition.
- [Current HTTP snapshot consistency](evidence/cpp-search-http-snapshot-v2-20261008T060500Z/README.md) (unavailable).
- Prior-application installed/isolation acquisitions: `evidence/cpp-shared-declaration-clean-install-v2-20261008T041556Z/` and `evidence/cpp-shared-declaration-isolated-install-v2-20261008T041728Z/`; these do not qualify the revised application.
- [Public cancellation and standalone ownership gap](../design/vj-cpp-cancellation-ownership-audit-2026-10-08.md).
- [Mixed-lifecycle workload and qualification boundary](../design/vj-d14k-mixed-lifecycle-benchmark-contract-2026-10-08.md).

Dated notes below retain their exact older generations. They are not the current status table.

## Reproduction owners

Set `VJ` to the exact admitted native-baseline `bin/vj` recorded in this phase's `product-identity.json`; verify its SHA-256 and `build-info` first. `EVIDENCE` names a fresh phase evidence directory, and generated components/packages use a separate product directory.

Existing executable commands:

```sh
"$VJ" check vjblog/api.vj
"$VJ" build vjblog/api.vj --emit program -o "$EVIDENCE/blog.vjp"
"$VJ" run "$EVIDENCE/static/importedUnusedError.vj"
python3 scripts/checks/release/test_stage_cpp_runtime.py
cmake -S engine/cpp -B "$COMPONENT_BUILD" -DCMAKE_BUILD_TYPE=Release -DVJ_EXECUTION_SOLUTION=cpp-native-baseline -DLLVM_DIR=/opt/homebrew/opt/llvm@18/lib/cmake/llvm
cmake --build "$COMPONENT_BUILD" -j2
ctest --test-dir "$COMPONENT_BUILD" --output-on-failure
```

The static-negative command must fail with an imported-source diagnostic and no forbidden effect. CMake/CTest qualify only their actual component cases. The LLVM path shown is the admitted local macOS toolchain, not a portable release recipe.

The large-dataset generator and selected-read source/artifact runner now exist:

```sh
python3 scripts/benchmarks/test_vjblog_d14k.py
python3 scripts/benchmarks/vjblog_d14k.py --template "$TEMPLATE_DATABASE" --output "$FRESH_DATASET_DIRECTORY"
python3 scripts/benchmarks/check_vjblog_d14k_products.py --vj "$VJ" --node "$NODE" --app vjblog/api.vj --dataset "$FRESH_DATASET_DIRECTORY" --evidence "$FRESH_EVIDENCE_DIRECTORY"
```

The read runner sets the existing application configuration `VJBLOG_RATE_LIMIT_MAX_REQUESTS=100000` equally in both products and records it. The initial default-limit failure is retained: both products enforce the normal 100-request minute bucket. It submits three repetitions of each case at client worker limits 1/16/64; this is correctness admission, not a measured achieved concurrency or throughput. Selected post mutation/transaction and installed read/post runners now exist; broader business mutation, public cancellation and complete installed application coverage remain incomplete. No hypothetical script is presented as a reproduction command.

The post lifecycle/late rollback runner is now executable:

```sh
python3 scripts/benchmarks/check_vjblog_post_atomicity.py --vj "$VJ" --node "$NODE" --app vjblog/api.vj --dataset "$FRESH_DATASET_DIRECTORY" --evidence "$FRESH_EVIDENCE_DIRECTORY"
```

It uses the D14K template's verified public `admin` fixture credential, not the old category-write fixture's different credential. See [the post transaction decision](../design/vj-post-transaction-control-2026-10-06.md) and [product evidence](evidence/cpp-post-atomicity-audit-20261006T144424Z/README.md) (unavailable). The Node batch retains a single connection for all core post/taxonomy writes. Revisions remain separately best effort, as in VJ. This control change creates a new benchmark identity, not an engine performance result. Selected concurrent-writer final-state cases now pass; concurrent HTTP read snapshots, public cancellation and complete installed application coverage remain incomplete.

Initial evidence lives in `docs/plan/evidence/cpp-production-admission-20261005T102205Z/`. One imported-unused-body negative case passes. The staging unit suite initially failed because a conflict fixture targeted retired `vj-server`; the fixture now targets declared `vj` and supplies a valid identity, and all six tests pass. This repair retains the conflict assertion. A real native macOS package was subsequently staged and passed its image/content/dependency validator. From an empty working directory with runtime-library search variables removed, a copied application workspace passed full static checking, checked-artifact construction, and source/artifact HTTP 200 JSON smoke for three healthy routes. These checks are scoped smoke evidence, not complete installed application, failure or expanded performance acceptance.

## Work order and completion

### Historical acquisition update before SQLite-policy v2 (2026-10-08)

The ten-round source-read capture remains active; partial cohorts are not accepted
performance results. Configuration probes establish matching SQLite version
3.53.4 but differing global memory-statistics build policy between the Node
control and VJ's default owner. Contention contribution is still a hypothesis.
See [the dependency audit](../design/vj-sqlite-global-allocation-statistics-audit-2026-10-08.md).
The same audit retains a new check/run disagreement for implicit async-main result
metadata. The measured explicit-result app is unchanged; no live benchmark input
was rebuilt or altered.

The selected bounded pool-width design is implemented in a fresh default-native
product. Private memory retains one connection; file-backed width follows bounded
worker capacity. The updated component suite validates two held file leases,
shared committed state, exhaustion/release and successful closure of both
connections. Ordinary source/artifact and both Node modes pass 1,116 selected
reads and all 32 post cases. Evidence: `evidence/cpp-bounded-pool-20261007T165321Z/`.
Ten alternating uninstrumented source-read rounds are active. Results are pending,
and this generation still needs the other C++ policy, installation, artifact,
full-write and remaining semantic/lifecycle acceptance scopes.

Paired D14K CPU capture now validates 18,600 responses, unchanged inputs/state and terminal groups. VJ request-phase running CPU is dominated by database workers (97.8%). A source-confirmed one-connection pool limits file-backed statement concurrency despite two service workers. See [paired diagnostics](evidence/cpp-d14k-paired-profile-20261007T164221Z/README.md) (unavailable) and [selected pool-width design](../design/vj-sqlite-pool-width-decision-2026-10-08.md). This is attribution/design progress, not a scored improvement; historical small-fixture CPU ratios remain unexplained.

Four other fresh C++ policies pass shared-runtime requalification: 4,464 validated D14K reads, 128 selected post cases and four imported-unused-body negatives. See [the audited acquisition](evidence/cpp-strategy-requalification-20261007T162101Z/README.md) (unavailable). The temporary outer driver's interruption cleanup remains unqualified; actual successful groups exited without forced cleanup. These results do not measure performance.

The current native producer was freshly staged, copied outside the repository with the current declared application workspace, and passed the selected read/post runners from an independent empty working directory. See [clean-install evidence](evidence/cpp-clean-install-current-20261007T163349Z/README.md) (unavailable). `--working-directory` now selects and records artifact-build and server-launch directories in both permanent runners; build and runtime environments scrub overrides. The explicit-manifest imported-unused-body negative passes. The initial no-manifest negative lacks a useful diagnostic, and remains a recorded gap. No filesystem-access sandbox or complete static/application acceptance is claimed.

1. The V4 selected source-read acquisition and replay are complete; preserve its [current scoped scores and limits](evidence/cpp-normalized-parameters-v4-20261007T193728Z/comparison.md) (unavailable) as the baseline for the next compiler change.
2. Implement definition-owned parameter identities and concrete instance collection before type capture, with generic/callback/closure/source/artifact acceptance.
3. Implement the selected cancellation ownership contract and qualify request isolation, resource retirement and HTTP/non-HTTP signal behavior through ordinary product paths.
4. Complete broader business mutation, read-snapshot, uniqueness and error contracts with independent response/state oracles before timing them.
5. Stage and relocate the exact current product from its build-owned receipt, qualify source/artifact/static negatives from an external empty directory, and establish the declared platform coverage.
6. Acquire the remaining equivalent source/artifact/write/concurrency performance matrix and matched profiles. Attribute historical small-workload ratios only to their exact recorded generation and work; record unknowns when a causal comparison is missing.

Completion requires every selected matrix row to have applicable passing product evidence and every published performance metric to meet its floor in every retained pair. A missing runner, unproved contract, component-only test or historical measurement remains incomplete. No completion percentage or projected date is assigned.

## Proportionate change review

Backend/automation value: reliable source execution, real data and mutation behavior, bounded cancellation and resource release, and reproducible deployment. Agent verification/repair: stable case IDs, independent expected results, exact commands and explicit unknowns. Placement: engine owns execution/lifetimes; app owns business queries; the Node control and benchmark harness own equivalence; packaging owns relocation/install. Complexity cost: broader fixtures and contract admission precede performance edits. No retired queue is reactivated.

## Forward result completion checkpoint (2026-10-08)

Initial implicit-unit product verification passes 27/30 commands; forward unit
source and artifact construction remain blocked. A new ordinary-source
forward-valued reproduction rejects both check and run with an unknown integer
argument; its declaration-before-call counterpart passed. Evidence:
`evidence/cpp-forward-value-reproduction-20261008/result.json`.
The permanent semantic runner now plans 34 commands. Three runner predicate tests
pass and read-only review confirms exact output matching. Neither a full 34-command
run nor a repaired product is claimed. S01/S02 remain incomplete until signature
identity and dependent checking are completed at the semantic owner.

## Current dependency-completion product checkpoint (2026-10-08)

[Generation v5](evidence/cpp-function-completion-v5-20261008T011500Z/README.md) (unavailable)
builds and passes1,116 selected reads plus all32 post cases across four lanes.
Extended semantic checks pass60/73: nine source/artifact failures concern legal
receiver/generic calls; four additional proposed method-overload gates contradict
current duplicate-method policy and require explicit contract classification.
Neither category is silently accepted. Original forward unit/value, chain,
caller type-shadow, namespace, annotated recursion and cross-function overload
cases now pass. All44 Rust/Cargo inputs unchanged. A matched diagnostic profile
is running separately; current-version scored performance and fresh installation
remain unqualified. S01/S02/Q01 and full production completion remain open.

## Remaining ownership/compiler designs (2026-10-08)

The active SQLite acquisition inputs remain frozen. Read-only source audits found
that scheduler cancellation is global, HTTP abort detaches delivery while retaining
work, and non-HTTP automation does not install the standalone graceful signal owner.
[Cancellation ownership audit](../design/vj-cpp-cancellation-ownership-audit-2026-10-08.md)
records the proposed domain/controller contract and ordinary-product lifecycle gates;
it is not implementation or T01 acceptance evidence.

[Canonical checked-call/formal design](../design/vj-cpp-checked-call-parameter-normalization-2026-10-08.md)
records receiver transport and alias gaps, plus the distinct template/concrete-instance
boundary. Source/artifact receiver and generic-method failures remain unresolved.
S01/S02 are not closed by a passing representative application alone.

## Shared SQLite policy: completed selected read comparison (2026-10-08)

Ten alternating rounds and independent replay validate 248,000 responses with
unchanged inputs and all selected per-round Node metric floors satisfied.
New VJ median throughput is 209.932 responses/s, CPU is 9.556 ms/response,
p95 is 163.613 ms, startup proxy is 49.188 ms and peak RSS is 60.102 MiB.
The matched stats-enabled VJ medians are 129.919 responses/s and 14.194 ms CPU.
This is current selected source-read evidence, not full production acceptance.
See [absolute values, paired ranges and measurement limits](evidence/cpp-sqlite-policy-v2-20261007T183834Z/comparison.md) (unavailable).
Artifact/write performance, cancellation, fresh installation, receiver/generic
execution and historical small-workload attribution remain open.

## Checked-call admission and contract classification (2026-10-08)

The unchanged current SQLite-policy product passes 63/72 semantic commands.
Nine legal receiver/generic source/build/artifact failures remain open. The
proposed duplicate-method overload fixture is now an explicit negative gate
under the existing duplicate-method rule; all three pre-effect rejection gates
pass. The previous 60/73 acquisition is retained, not rewritten. This change
corrects acceptance classification and does not establish engine progress.
See [classification and exact evidence](evidence/cpp-call-contract-classification-20261007T191237Z/README.md) (unavailable).

## Normalized parameter product checkpoint (2026-10-08)

The [v4 product](evidence/cpp-normalized-parameters-v4-20261007T193728Z/README.md) (unavailable)
implements shared named/lambda formal publication and receiver-first calls.
It passes 90/93 semantic commands, 1,116 selected reads, all 32 selected post
cases, four predicate tests and the checked C++ frontend regression target.
Three generic impl execution/artifact gates remain open; no static-check failure
is waived. All 44 Rust/Cargo inputs are unchanged. Earlier SQLite-policy scores
do not qualify this changed compiler generation; fresh scored comparison is
required. Public cancellation, full matrix and current clean installation
remain incomplete.

## Concrete instance design prepared during frozen acquisition

[The concrete execution instance design](../design/vj-cpp-concrete-execution-instance-design-2026-10-08.md)
records definition/parameter identities, immutable instance views, closure and
escaping callable coverage, recursive collection, ownership, artifact admission
and migration gates. It also identifies selected-path name-based substitution
as a source risk requiring a call reproduction; this is not a verified runtime
failure or implemented generic execution. V4 remains 90/93 and the active
performance capture inputs remain frozen.

## Completed V4 source-read comparison

Ten alternating rounds and independent replay validate 248,000 responses with
unchanged inputs and all 100 per-pair Node floors passing. Current V4 medians
are 50.249 ms startup proxy, 208.046 responses/s, 164.856 ms p95, 9.662 ms
CPU/response and 60.805 MiB peak RSS. This is a correctness change retaining
the selected performance floor, not a demonstrated speed gain. Full primary
matrix, distinct startup endpoints and artifact/write/concurrency timing remain
incomplete. See [absolute values and all paired ranges](evidence/cpp-normalized-parameters-v4-20261007T193728Z/comparison.md) (unavailable).

## Reproduced generic identity and execution gaps

After completed performance acquisition released its inputs, an ordinary-product
alpha-renaming pair reproduced name-sensitive generic specialization. Same-name
T is wrongly specialized as receiver int; distinct U passes check but cannot
produce a concrete execution graph. The expanded suite is 91/101, including
26/27 expected static-check outcomes. No failure is waived. This adds uncovered
correctness scope to the earlier 90/93 checkpoint; it is not a new product
regression or a performance change. See [exact expanded evidence](evidence/cpp-generic-identity-admission-20261007T201934Z/README.md) (unavailable).

## Declaration identity checkpoint (2026-10-08)

Evidence: `evidence/cpp-generic-target-identity-20261007T210855Z/`. The guarded build passed; 92 of 101 semantic commands pass, including all 27 static-check contracts. Three legal generic programs still fail source execution and artifact construction; their artifact gates consequently remain unqualified.

The catalogue now preserves canonical impl/method parameters across signature and body checking, and both receiver owners resolve the actual impl target syntax. Read-only review accepted these corrections; nominal receiver/operator matching by name remains an open defect. Component, type-pack roundtrip, representative application, and performance gates are not yet acquired for this generation. V4 benchmark results apply only to V4.

## Nominal owner admission checkpoint (2026-10-08)

Evidence: `evidence/cpp-nominal-owner-admission-20261007T211529Z/`. Product build and frontend component target passed; semantic contracts remain 92/101, including 27/27 static checks. D14K reads passed 1,116 responses over four source/artifact/Node lanes, with unchanged inputs. Rust's 44 files and the eight snapshotted implementation/test files remained unchanged during acquisition.

Nominal binding now authenticates declaration ownership, and semantic-pack v12 preserves relocatable owner metadata. Read-only review accepted the owner admission checks; complete codec restoration and actual declaration-offset verification remain open. Nine legal generic execution/artifact commands still fail. No current-generation performance, write, installation or cancellation acceptance is inferred.

## Shared substitution graph checkpoint (2026-10-08)

Evidence: `evidence/cpp-substitution-graph-v2-20261007T212147Z/`. The guarded product build and frontend component target passed, with 92/101 semantic commands, 27/27 expected static checks, and 1,116 representative read responses across four source/artifact/Node lanes. All nine snapshotted source files and 44 Rust file identities remained unchanged during acquisition.

The shared production type-substitution visitor now memoizes recursive composite construction, preserves source immutability and canonical parameter identities, reuses nonrecursive unchanged output identities, and rejects observed malformed/depth/arena failures. Permanent component assertions cover recursive struct/array and alias/union graphs, repeated roots, unchanged identity, and resolved-variable-cycle failure. This is a prerequisite, not concrete function instance acceptance: the same nine generic execution/artifact commands remain failing.

Read-only review found no traversal or pointer-reuse blocker. It identified a remaining allocation cost: unchanged composites currently allocate provisional nodes and edge arrays before returning original pointers. Before performance qualification, evaluate staged change discovery so unrelated substitutions avoid these arena allocations. General-heap memo allocation follows the existing no-exceptions compiler policy and is not a recoverable OOM guarantee. Fresh performance and broader production gates remain open.

## Substitution impact staging checkpoint (2026-10-08)

Evidence: `evidence/cpp-substitution-impact-v2-20261007T212916Z/`. Product build and frontend component target passed; semantic contracts remain 92/101 including 27/27 static checks. The current generation passed 1,116 reads and 32 selected post-write cases; each of the four source/artifact/Node lanes observed and preserved six late-failure atomicity cases. Nine snapshotted source files and 44 Rust identities remained unchanged.

Reverse dependency preflight now avoids arena allocation for unaffected substitutions, with permanent arena-usage/type-count assertions for acyclic and recursive graphs. No startup/CPU/RSS/latency gain is inferred from these assertions. The generic call publication/collection/lowering boundary remains unfinished; its nine execution/artifact failures remain visible. End-to-end codec, complete business errors/writes, cancellation/resource lifecycle, fresh installation and current-generation performance gates remain open.

## Generic call publication checkpoint (2026-10-08)

Evidence: `evidence/cpp-generic-call-publication-v3-20261007T220102Z/`. Product build and frontend component target passed. Correction after raw-result audit: this acquisition recorded 89/101 commands and 26/27 static checks; three negative receiver commands correctly rejected execution but failed a stale diagnostic oracle, in addition to the nine generic execution/artifact failures. The earlier 92/101 summary for this generation was inaccurate. Current-generation D14K reads passed 1,116 responses; selected post writes passed 32/32 cases with six observed/preserved late-failure atomicity cases per lane. Twelve snapshotted source files and 44 Rust identities remained unchanged during acquisition.

Complete call signatures, declaration-ordered own arguments and separate receiver bindings are now published for successful generic calls, including unoverloaded calls that previously lacked these facts. Permanent metadata assertions cover six representative call records. Qualified receivers avoid repeated semantic traversal and preserve conversion records. Read-only review accepted this scope.

Nine generic execution/artifact gates remain failing because discovery and lowering still consume templates and declaration-only IDs. Concrete instances and shared typed views are the next implementation boundary. Current performance, full codec/installation, lifecycle/cancellation and broader business gates remain unqualified.

## Common instance type view checkpoint

Evidence: `evidence/cpp-instance-type-view-v3-20261007T220841Z/` and `evidence/cpp-instance-view-diagnostic-contract-20261007T221041Z/`. Guarded product build and frontend component target passed. The exact unchanged binary passed 92/101 commands and 27/27 static-check contracts with the corrected receiver diagnostic oracle. The original 89/101 acquisition is retained. All nine generic execution/artifact gates remain failed.

The generation passed 1,116 selected reads across four source/artifact/Node lanes and 32/32 selected post writes. Five snapshotted C++ implementation/test files and the Rust pins remained unchanged. Read-only C++ and Python reviews found no remaining actionable issue in this increment. This qualifies the shared type-view boundary for the tested shapes; concrete instance/call/closure collection, remaining raw template reads, full lifecycle/installation acceptance and equivalent performance acquisition remain pending. No historical timing result is transferred.

## Concrete execution and unified product checkpoint

Evidence: `evidence/cpp-execution-instances-v5-20261007T222722Z/`. Guarded product build and frontend component target passed; all 121 semantic commands pass, including 32/32 static checks. The same generation passes 1,116 selected read responses and 32/32 selected post writes. All snapshotted implementation/test files and Rust file pins remained unchanged during acquisition.

Source execution and artifact construction now share the concrete collector and ground CFG producer. Both source and decoded artifacts enter `CheckedProgramSession`; ordinary source releases compiler owners before effects. The old declaration-only incremental source submission is no longer an ordinary-product compiler. Earlier v1-v4 acquisition failures are retained, including compile errors and the evidence that artifacts worked while ordinary source still captured templates.

This closes the former nine fixture gates and expands the matrix; it does not close all language/runtime/product acceptance. Escaping generic callable values, installation of this generation, complete cancellation/resource contracts, the small-workload CPU attribution, full write business coverage and fresh equivalent performance remain pending.

## Current packaged installation checkpoint

`evidence/cpp-instance-clean-install-v3-20261007T223434Z/` verifies a packaged, extracted v5 installation outside the checkout, with byte-verified staged files and an external empty working directory. Installed build-info, 1,116 selected read responses and 32 selected post writes pass. Stage provenance records both original and relocated/signed hashes; their difference is expected. Repository access denial and formal release acceptance are not established.

The fresh ten-round D14K source-read benchmark under `evidence/cpp-instance-equivalent-read-20261007T223557Z/` is terminal and independently replayed: all 248,000 responses and all 100 Node metric floors pass. Its startup metric remains a combined readiness/first-valid-health proxy. Separate readiness/first-request, artifact/write/installation performance and original small-workload attribution remain open.

## Original small-read attribution input recovery

`evidence/cpp-small-read-attribution-audit-20261007T225407Z/` locates the retained original five-post fixture, three-route read mix, rollback FULL policy, synchronous Node control, original product/provider records and 507 MB source archive. This is an offline audit; archive/provider identities are not freshly verified and no new CPU profile exists. Restore/authenticate exact historical inputs after the running scored acquisition before claiming a root cause for the historical 1.402-1.487 ratio. The D14K cost reduction cannot substitute for that comparison.

## v5 source-read performance checkpoint

The exact v5 generation passes ten rounds and all 100 individual paired Node floors for the selected D14K source-read scenario. Absolute values, all paired ranges and scope limits are in `evidence/cpp-instance-equivalent-read-20261007T223557Z/comparison.md`. Against the preceding source owner, startup proxy is 1.169870 and RSS 1.065983; CPU/throughput are unchanged within observed variation. Attribute that startup/memory regression before claiming architecture performance gains. Q01 remains incomplete because startup endpoints, artifact/write/installation timing and broader workload/lifecycle gates remain open.

## Current small-read control checkpoint (2026-10-08)

The current v5 ordinary-source product and current two-query Node control pass the selected three-route correctness contract for 2,400,000 responses over ten alternating pairs. Every one of 50 per-round core performance floors passes. [Absolute values, ranges and limitations](evidence/cpp-small-read-current-equivalent-score-20261007T232434Z/comparison.md) (unavailable) qualify only concurrency16 source reads. CPU/response paired median is 1.228347, range1.199039–1.440545.

Separate diagnostic evidence records equal query counts after separating Node setup PRAGMAs, but metadata row representation and connection counts differ. Historical A01 attribution remains open; these new-version results are not a causal explanation of the original ratio. T01 cancellation and the remaining expanded source/artifact/installation/write/lifecycle matrix remain incomplete. The new call-boundary document is a conditional proposal, not completed implementation.

## T01 internal domain registry checkpoint (2026-10-08)

[cpp-cancellation-domain-v3](evidence/cpp-cancellation-domain-v3-20261007T233416Z/README.md) (unavailable) passes the standalone C++20 ASan/UBSan component test and read-only ownership review. It establishes internal domain identities, subtree cancellation, separate work/capability retention, first cause and safe generation reuse. It does not establish source cancellation or scheduler/service integration. T01 remains incomplete; no new product performance or lifecycle claim is accepted.

## Scheduler cancellation product checkpoint (2026-10-08)

Current product `36b9e19a...cb73b` passes guarded build,121/121 semantic/source/artifact commands with32 static checks,1,116 reads and32 writes. Three ASan/UBSan CMake targets pass session-root task/native retention, late completion, reentry safety and cancelled database observer gates. See [product evidence](evidence/cpp-cancellation-product-20261007T234736Z/README.md) (unavailable) and [scheduler evidence](evidence/cpp-scheduler-cancellation-v3-20261007T234614Z/README.md) (unavailable).

T01 remains incomplete: no source cancellation authority, per-request domain integration, compiled-loop safe point, commit/cancel ordering or complete native resource retirement proof. Installation and current-version performance require fresh acquisitions; earlier v5 scores do not qualify the changed runtime.

[Fresh cancellation-product score](evidence/cpp-cancellation-small-read-score-20261007T235223Z/comparison.md) (unavailable) completes ten alternating pairs/2,400,000 validated source-read responses; all50 selected core floors pass, with CPU paired median1.324240 and range1.280371–1.563612. This requalifies only the fixed three-route source-read workload at concurrency16. Full T01 and the expanded product matrix remain incomplete. Measurement reconstruction and evidence-hashing limitations are retained in the report.


## Transaction retirement component checkpoint (2026-10-08)

Evidence: `docs/plan/evidence/cpp-transaction-cancellation-v8-20261008T001816Z/`. All four selected ASAN/UBSAN targets passed with unchanged inputs. The implementation separates logical cancellation, source capability reachability, and native lease retirement. Cleanup acknowledgement follows generation-specific rollback/close readiness on the execution owner.

| Requirement | Current evidence | Limit |
| --- | --- | --- |
| Idle uncommitted transaction cancellation | Component passed; retained capability does not block rollback | Root scheduler cancellation only |
| Waiting COMMIT cancellation | Real in-flight SELECT keeps COMMIT waiting; persisted row count remains zero | Already admitted COMMIT cancellation is not established |
| Waiting standalone mutation | INSERT blocked by the transaction lease is never submitted after cancellation | Complete driver/storage fault matrix remains open |
| Waiting BEGIN cancellation | Second BEGIN is rejected before native admission | Source-language scoped cancellation remains open |
| Capability collection before cleanup | Coordinated GC expires transaction state; retained work waits for cleanup receipt | Full heap/resource-pressure matrix remains open |
| Cancellation notifications | Stable subscription disconnect and reentrant cancellation checks passed | Allocation-failure cause fidelity is unverified |
| Ordinary source/artifact/installed product | Fresh product acquisition is pending | Component results do not satisfy this row |
| Performance | No new performance acquisition for this generation yet | Previous binary scores do not qualify this source |

Design and ownership contract: `docs/design/vj-cpp-transaction-retirement-contract-2026-10-08.md`. Failed generations v1 through v5 remain archived; v6/v7 are intermediate component checkpoints. No Rust files were changed by this work. This checkpoint does not complete production acceptance.


## Transaction-retirement product checkpoint (2026-10-08)

The exact C++ native-baseline ReleaseFast product is `20a0a827a293bf9a12b8583de46157517551a86b0ae187731dd9f9f8f071c1f4`. Its ordinary-product evidence under `evidence/cpp-transaction-retirement-product-20261008T001909Z/` passes all 121 semantic/source/build/artifact commands, 1,116 selected D14K read validations, and 32 selected post write/fault cases. Product/build inputs and all 42 Rust identities remained unchanged. The internal transaction retirement contract passes the separately recorded four-target ASAN/UBSAN component acquisition; this is not public scoped cancellation acceptance.

Fresh performance evidence: `evidence/cpp-transaction-retirement-small-read-score-v2-20261008T002152Z/`. Ten alternating source/Node pairs validate 2,400,000 responses and all 50 per-round core floors pass. Source/binary/fixture pins remain unchanged, and hashing/sealing begins after terminal completion.

| Metric | VJ median | Node median | Paired VJ/Node median [min, max] |
| --- | --- | --- | --- |
| startupProxyMs | 60.334167 | 76.164729 | 0.802862 [0.486840, 0.950793] |
| throughput | 22816.215767 | 18270.468021 | 1.248803 [1.174242, 1.261265] |
| p95Ms | 1.076042 | 1.496833 | 0.719402 [0.695747, 0.755025] |
| cpuMsPerResponse | 0.070600 | 0.056632 | 1.246923 [1.238750, 1.318160] |
| peakRssMiB | 45.765625 | 132.101562 | 0.346016 [0.337825, 0.375112] |

The fixture has five posts and three read routes at concurrency 16. It is an authenticated copy of the preceding preprovisioned database, prepared before both runtimes' measured launches. No compiled application cache was copied. A prior empty-fixture attempt failed before timing because the independent migrator was absent; that failure remains retained.

CPU and peak RSS replay from raw same-process snapshots; throughput replays from the retained duration scalar. Startup remains first-health proxy and p95 remains a retained aggregate without individual samples. All absolute ranges and evidence limits are in comparison.md. This acquisition qualifies the new binary only for the named small source-read scenario. The historical 1.402–1.487 CPU attribution remains open: Node's absolute CPU changed between cohorts, so the current 1.246923 ratio cannot be credited causally to transaction retirement changes. Expanded workload, artifact/write/installed timing, public cancellation, complete failure/resource matrices, and full production acceptance remain open.


## Current transaction-retirement installation checkpoint

`evidence/cpp-transaction-retirement-clean-install-v2-20261008T002624Z/` qualifies selected installation behavior for the new `20a0a827...071c1f4` producer, superseding transfer of the v5 installation result. The existing release stager captured the exact build-owned receipt, authenticated loader relocation/signing, and produced a versioned package. A tar archive was extracted outside the checkout and its complete installed byte set verified. Installed build-info, 1,116 selected read validations, and 32 selected write/fault cases passed from an external empty working directory. Producer and installed bytes remained unchanged. The initial orchestration parent-directory error is separately retained.

This closes the fresh-generation selected relocation gap only. Repository access denial, formal release acceptance, other platform claims, full installed lifecycle behavior, and installed-path performance remain unqualified. Internal cancellation coverage is still root-scheduler/component coverage; it does not establish public request/task scoped cancellation. Allocation-failure cause fidelity remains an explicit unresolved correctness gate.


## Allocation-atomic cancellation checkpoint (2026-10-08)

`evidence/cpp-cancellation-commit-v2-20261008T003058Z/` passes five selected ASAN/UBSAN targets, including sixteen allocation-budget attempts. Rejected cancellation leaves domain state Active and observers Pending; committed cancellation terminalizes all nonterminal observers without another cause allocation. Repeated cancellation, synchronous first-cause diagnostics and late native acknowledgement pass with zero owner allocation budget. The earlier temporary-owning-argument defect and failed gate remain retained under v1.

Fresh ordinary product `f266366d831c6eff8976e92091454a4715abfb972f97fa31e8742282f1c42290` passes 121 semantic/source/build/artifact commands, 1,116 selected read responses and 32 post write/fault cases under `evidence/cpp-cancellation-commit-product-20261008T003212Z/`. Source, product and Rust pins remain unchanged. `evidence/cpp-cancellation-commit-d14k-score-20261008T003451Z/` is a live ten-round expanded read acquisition comparing this candidate, the admitted transaction-retirement reference, and Node synchronous/two-worker controls. No performance result is claimed before its terminal receipt and independent replay.

The previous 1.246923 CPU ratio and packaged installation qualify only the previous 20a0a827 generation. Current installation/performance, public scoped cancellation, native callback allocation-failure progress and complete production acceptance remain open. The allocation-atomic component gate resolves the earlier task cause-fidelity defect within its tested scope; it does not establish every native failure contract.


## Allocation-atomic cancellation D14K score (2026-10-08)

Evidence: `evidence/cpp-cancellation-commit-d14k-score-20261008T003451Z/`. Acquisition and independent replay pass all 40 cohorts, 248,000 validated responses and 100 individual Node metric floors. Exact current product: `f266366d831c6eff8976e92091454a4715abfb972f97fa31e8742282f1c42290`. Inputs remained unchanged.

| Metric | Current C++ median | Node sync median | Node workers median |
| --- | --- | --- | --- |
| startupProxyMs | 66.325896 | 77.206480 | 84.387521 |
| throughputPerSecond | 213.430565 | 113.309265 | 214.048203 |
| p95Ms | 166.265041 | 254.632937 | 155.395292 |
| cpuMsPerResponse | 9.379388 | 8.718291 | 9.306685 |
| peakRssMiB | 66.093750 | 108.984375 | 143.273438 |

All absolute and matched-ratio ranges are retained in comparison.md and paired-ratio-summary.json. This qualifies the fixed D14K ordinary-source read scenario only. Startup is a combined readiness/first-health proxy; client saturation independence is not established. Artifact/write/installed timing, public scoped cancellation, native callback allocation-failure progress, broader production matrices and historical small-read CPU attribution remain incomplete. No overall performance gain is inferred from this cancellation change.


## Current f266 installation checkpoint (2026-10-08)

`evidence/cpp-cancellation-commit-clean-install-20261008T010011Z/` authenticates capture, staging, archive extraction, installed build-info and the exact current allocation-atomic cancellation producer. The relocated package passes 1,116 selected D14K read responses and 32 selected post write/fault cases from an external empty working directory. Original and installed identities remain unchanged; loader relocation/signing identities are disclosed independently.

This closes the current-generation selected relocation gap. Full repository denial, broader installed lifecycle/semantic coverage, formal release/platform qualification and installed timing remain open. The source-read D14K score qualifies the source producer and is not silently assigned to the modified installed bytes. Historical small-read CPU attribution, public scoped cancellation, artifact/write/installed performance and complete resource failure contracts remain incomplete.

## Request-thread ownership diagnostic checkpoint (2026-10-08)

[Retained acquisition](evidence/cpp-request-thread-profile-20261008T010744Z/README.md) (unavailable) validates 360,000 selected source-read responses and retains every request span. Both VJ windows attribute approximately 37% of observed thread CPU to SQLite worker threads, with approximately 63% on the main thread. These are thread-counter observations, not causal excess-cost allocations. Short-window process counters and independent clock-origin admission are missing; A01 remains incomplete. The next attribution acquisition must close these boundaries before selecting a runtime redesign. No engine or Rust implementation changed in this checkpoint.

## Process/thread bracket reconciliation checkpoint (2026-10-08)

[Fresh diagnostic evidence](evidence/cpp-request-thread-reconciliation-v2-20261008T011249Z/README.md) (unavailable) validates 360,000 selected source-read responses with bounded empirical clock mapping. Process counters now enclose every thread/sample window. Separate helper startup leaves 62.840–99.273 ms of outer-window CPU outside the inner thread window; this is not an attributable residual. A01 remains incomplete. Tight same-invocation process/thread observation is the next measurement requirement. Diagnostic values are excluded from performance scoring; no engine/Rust changes or full production acceptance are claimed.

## Tight process/thread accounting checkpoint (2026-10-08)

[Final-observer application diagnostic](evidence/cpp-request-tight-thread-profile-v2-20261008T011630Z/README.md) (unavailable) validates 360,000 selected source-read responses with unchanged inputs. Process and thread counters reconcile within 0.033–0.089 ms, with 47.625–74.292 microsecond snapshot brackets. Approximately 42% of VJ observed CPU belongs to sampled SQLite worker threads; remaining observed CPU is on the main thread. This closes the large helper-boundary gap, not historical causal attribution. SQL/result-transfer and active stack owner analysis remain required; A01 and overall production acceptance remain incomplete. Rust and engine execution code remain unchanged.

## SQLite worker phase attribution checkpoint (2026-10-08)

[Fresh phase diagnostic](evidence/cpp-request-sql-cost-20261008T011846Z/README.md) (unavailable) validates 360,000 source-read responses and complete zero-drop task ledgers. Each VJ cohort executes 120,008 queries with only nine external prepares. External prepare totals 0.253–0.286 ms; step totals 1,780.560–1,921.358 ms and accounts for 86–87% of query worker CPU, while row decoding totals 50.947–54.147 ms. External prepare reuse and decoding are therefore not the dominant measured worker costs. Internal recompile versus SQL execution, equivalent Node costs, and main-thread excess remain unresolved. A01 is incomplete; no production performance improvement is claimed.

## Statement native-work diagnostic checkpoint (2026-10-08)

[Current rebuilt product diagnostic](evidence/cpp-request-statement-work-20261008T012218Z/README.md) (unavailable) validates 360,000 responses. Both VJ cohorts have identical 120,008 runs, 30,001 internal recompiles/sorts, 5,550,555 full-scan steps and 37,593,022 VM steps. Internal recompilation is real despite nine external preparations, but exact per-SQL and equivalent Node native counts remain unknown. Four component gates and 121 semantic/source/build/artifact commands pass. Earlier installed/write/expanded scores do not qualify this new binary; overall acceptance and A01 remain open.

## SQL CPU boundary comparison checkpoint (2026-10-08)

[Fresh Node/VJ ownership acquisition](evidence/cpp-node-sql-cpu-ownership-v2-20261008T012705Z/README.md) (unavailable) validates 360,000 responses and 120,008 SELECTs per service with complete Node diagnostic receipts. VJ native query CPU is 2.091–2.194 s; Node synchronous SELECT method CPU is 2.102–2.112 s. Diagnostic paired process gaps remain 1.207–1.296 s. Boundaries include readiness and different result-conversion scopes, so exact subtraction is unqualified; evidence directs the next investigation to non-SQL execution/scheduling/value publication/handoff. A separate read-only mechanism probe shows identical posts SQL work/reprepare counts on VJ SQLite with or without clearing bindings. A01 and complete production acceptance remain open.

## Real Running-sample CPU-profile checkpoint (2026-10-08)

[Time Profiler acquisition](evidence/cpp-real-cpu-profile-20261008T013328Z/README.md) (unavailable) validates 180,000 responses and qualifies 4,393 VJ/3,196 Node Running samples. Six disjoint VJ main-thread driver/call/frame/host-conversion leaf groups account for about 14% of main sample weight, while serialization, I/O, values and unknown code remain material. Current frames already use one pooled contiguous allocation. This provides a concrete shared-call-boundary design candidate, not a proven full excess-cost explanation or performance gain. A01, repeated profile stability and complete product acceptance remain open.

## Unified frame ownership implementation checkpoint (2026-10-08)

[Two-pair JIT-resolved CPU acquisition](evidence/cpp-real-cpu-code-ownership-20261008T013838Z/README.md) (unavailable) validates 360,000 responses and resolves VJ generated leaves to concrete function identities under disclosed nominal clock limits. Disjoint driver/call/frame/host-conversion leaves are 13.969–15.532% of main CPU sample weight. The reviewed unified-frame decision is selected for implementation; no total-excess allocation or speedup is established.

[First frame owner product](evidence/cpp-stable-frame-owner-product-20261008T015944Z/README.md) (unavailable) replaces movable reserved vector headers with stable execution-owned PMR-backed frame sequences. Four ASan/UBSan component gates, 121 semantic/source/build/artifact commands, 1,116 D14K read responses and 32 post cases pass. This is not the native-call switch. Current-binary installed/other-policy/performance gates remain open, alongside remaining broader production requirements.


## Stable frame owner source-read comparison (2026-10-08)

Evidence: `docs/plan/evidence/cpp-stable-frame-owner-small-read-score-v2-20261008T021133Z`. Ten alternating old/new/Node rounds completed 30 cohorts and 3,600,000 validated responses with graceful exits. Product binaries, seed and harness pins remained unchanged. Every cohort received the same empty content and media directory fixture before measured startup. The preceding acquisition failed independent Node readiness because these directories were absent; its evidence is retained.

New C++ medians: first-valid-health startup 63.102 ms; throughput 20,706.963 requests/s; aggregate p95 1.176 ms; CPU 0.075500 ms/validated response; peak RSS 47,505,408 bytes. Node medians: 74.910 ms, 18,256.737 requests/s, 1.555 ms, 0.056501 ms/response, and 138,682,368 bytes. Paired new/Node median ratios respectively: 0.832, 1.145, 0.767, 1.332, 0.342. CPU ratios ranged 1.269–1.702.

Paired new/old median ratios: CPU 1.010, throughput 0.980, p95 1.020, startup 0.983, RSS 0.980. The stable frame owner has not demonstrated a speed improvement; CPU pair ratios vary 0.859–1.337. This is a structural ownership prerequisite, not removal of the managed-call boundary. No causal performance gain is claimed.

Scope remains small public reads through ordinary source startup. This does not transfer to expanded datasets, full writes, artifact startup, clean installation, cancellation acceptance, or saturation capacity. Startup is first-valid-health timing; p95 is the harness aggregate. The historical 1.402–1.487 CPU control differs and is not replaced by this result. Next implementation target remains a common managed-call frame contract and removal of per-call outer-driver handoffs, followed by current-generation production gates.


## Return transfer generation (2026-10-08)

Evidence: `docs/plan/evidence/cpp-return-transfer-product-20261008T021723Z/`. The native-baseline/eager product passes build, 121 semantic commands, 1,116 expanded read responses and 32 transaction/fault cases. Return results are published before frame retirement; initializer frame and cursor replacement is staged and allocation-free at commit. Ownership review and two sanitizer component gates passed. No performance results from earlier binaries transfer to this generation. Direct managed calls, public cancellation, installed acceptance and full performance coverage remain open.


## Buffered identity generation checkpoint — 2026-10-08

Exact product identity and commands: `evidence/cpp-buffered-identity-product-20261008T033233Z/`. Semantic commands 121/121, expanded reads 1116/1116 across four lanes, transaction/fault cases 32/32 passed. The generation's small source-read benchmark passed 50/50 Node floors, but retained an approximately 12% paired startup regression against its predecessor. Expanded scored workloads, complete cancellation/resource contracts, and clean installation of this exact generation remain open.


## Shared declaration ownership generation — 2026-10-08

Exact generation: `evidence/cpp-shared-declaration-product-20261008T034306Z/`. Semantic 121/121, expanded reads 1116/1116 in four source/artifact/Node lanes, transactions/faults 32/32 passed. Final components passed 5/5 with scoped source hashes unchanged. The small-read benchmark passed 50/50 Node floors; startup no longer regressed against the predecessor in ten rounds. Its continued CPU/throughput and memory costs are recorded, not waived. Full cancellation, expanded scored workloads and clean installation of this generation are not completed by these gates.


## 2026-10-08 D14K source read performance — concurrency 16

Evidence: `evidence/cpp-shared-declaration-d14k-score-20261008T034943Z/`. Ten alternating rounds, forty cohorts, 248,000 qualified responses; all response/database/shutdown checks and final input byte-identity checks passed. All 100 per-round Node performance floors passed across sync and worker controls.

New VJ medians (ranges): startup 67.287 ms (55.252–94.762), CPU 9.258553 ms/response (9.193092–10.009132), throughput 216.697 requests/s (199.650–218.276), aggregate p95 162.817 ms (157.378–178.572), peak RSS 69,828,608 bytes (68,108,288–71,237,632).

Paired new/Node-sync medians: startup 0.8539, CPU 1.0774, throughput 1.8839, p95 0.6413, RSS 0.6097. Paired new/Node-workers: startup 0.7190, CPU 0.9968, throughput 1.0093, p95 1.0361, RSS 0.4656. Full absolute control values and all paired ranges are in the acquisition README/summary.

CPU brackets include client launch/teardown overhead; p95 is aggregate and throughput is the fixed mixed-read client workload. This qualifies the selected D14K source-read/concurrency-16 scope only. It does not explain the historical small-read CPU differential or qualify concurrency 1/64, mixed writes, artifact timing, current-generation installation or public cancellation. Those requirements remain open.


## 2026-10-08 current generation installed correctness

The shared-declaration generation was captured from its build-owned receipt, staged as a selected release candidate, archived and extracted outside the checkout. Corrected installation acquisition `evidence/cpp-shared-declaration-clean-install-v2-20261008T041556Z/` passes 1,116 D14K reads and 32 write/fault cases.

The unchanged binary also passes those gates when checkout file-content reads and executable mappings are denied, except acquisition runtime data: `evidence/cpp-shared-declaration-isolated-install-v2-20261008T041728Z/`. A retained denial witness proves the policy is active. Path metadata remains allowed; controls/tools are repository-based. Original producer and installed files remained byte-identical.

Failed path-selection and broader sandbox-policy acquisitions are retained separately. No runtime code workaround was introduced. This qualifies selected macOS ARM64 installed source/artifact correctness; installed performance, formal release acceptance, other platforms, public cancellation and broader lifecycle gates remain open.


## 2026-10-08 D14K source reads at concurrency 64

Evidence: `evidence/cpp-shared-declaration-d14k-c64-20261008T041852Z/`. Ten alternating rounds, forty cohorts, 248,000 qualified responses; all correctness/shutdown checks and final input byte identity checks passed. All 100 per-round Node floors passed.

VJ medians (ranges): startup 65.032 ms (55.095–90.496), CPU 9.606267 ms/response (9.369678–10.286054), throughput 208.709 requests/s (190.615–214.558), aggregate p95 704.892 ms (686.012–757.291), peak RSS 70,787,072 bytes (70,123,520–71,909,376). Paired new/Node-sync: startup 0.8616, CPU 1.0463, throughput 1.9508, p95 1.0866, RSS 0.6276. Paired new/Node-workers: startup 0.8146, CPU 1.0084, throughput 0.9976, p95 1.0413, RSS 0.4288. Complete absolute control values and all ratio ranges are in the acquisition.

CPU uses the observer bracket including client launch/teardown. p95 is aggregate; throughput is this fixed read mix, not a universal capacity result. This acquisition adds concurrency-64 source-read evidence only. Concurrency 1, mixed writes, artifact/installed performance, public cancellation and the historical small-read root-cause explanation remain open.


## 2026-10-08 D14K source reads at concurrency 1

Evidence: `evidence/cpp-shared-declaration-d14k-c1-20261008T044506Z/`. Ten rounds, forty cohorts, 248,000 valid responses; all correctness/retirement and final identity checks passed. All 100 Node floor checks passed.

VJ medians (ranges): startup 76.066 ms (56.549–85.600), CPU 9.554998 ms/response (8.709139–9.791151), throughput 100.771 requests/s (98.631–111.563), aggregate p95 33.886 ms (30.613–34.021), peak RSS 58,417,152 bytes (57,458,688–59,588,608). Paired new/Node-sync: startup 0.7860, CPU 1.0105, throughput 0.9844, p95 1.4549, RSS 0.5275. Paired new/Node-workers: startup 0.8978, CPU 1.0097, throughput 0.9859, p95 1.4372, RSS 0.4658. Absolute controls and all ranges are retained in the acquisition README.

Source-read D14K performance is now qualified at concurrency 1/16/64 for this generation and fixed workload. This does not qualify mixed writes, artifact/installed performance, full public cancellation or the historical CPU explanation. The largest identified route latency gap is out-of-range search pagination, where the captured VJ application executes three statements with repeated window/join work versus two statements in Node. Route analysis quantifies the end-to-end gap, not isolated SQL CPU. Query consistency/error contracts must precede changes and new application versions require full requalification.


## Search application generation — 2026-10-08

Single-statement snapshot search is implemented in VJ and Node. The corrected INTEGER-binding generation passes 1,116 source/artifact/Node reads and 32 write/fault cases: `evidence/cpp-search-snapshot-product-gates-v2-20261008T053424Z/`. Node route regressions pass 7/7.

The engine remains the recorded shared-declaration binary, but the application/control changed. Previous read-performance figures qualify the prior application only. New scored performance, HTTP concurrent-writer snapshots and installed application checks remain open; no acceptance status is carried over merely because the binary is unchanged.


## 2026-10-08 snapshot-search generation — D14K concurrency 1

Evidence: `evidence/cpp-search-snapshot-d14k-c1-score-20261008T053613Z/`. Ten rounds, two same-generation VJ replicas, Node sync/workers, 248,000 valid responses, all correctness/retirement and final byte-identity gates passed. All 200 per-round Node performance floors passed. VJ labels are replicas, not old/new implementations.

Replica B medians/ranges: startup 74.035 ms (63.939–96.184), CPU 8.761602 ms/response (8.644285–9.228677), throughput 109.486 requests/s (98.756–110.859), aggregate p95 23.712 ms (23.532–28.768), peak RSS 58,621,952 bytes (57,360,384–59,162,624). Replica A is independently retained in the acquisition table. Paired A/B versus Node workers respectively: CPU 1.0042/1.0440, throughput 0.9921/0.9485, p95 1.0158/1.0623, startup 0.6992/0.8466, RSS 0.4666/0.4647. All absolute controls and ratio ranges are retained.

Current target search-route mean is approximately 10.7–10.8 ms in VJ versus 10.2 ms in Node. Historical route/p95 values describe separate acquisitions; no paired causal improvement percentage or engine gain is claimed. Only the new generation's concurrency-1 source-read scope is qualified. Higher concurrency, mixed writes, HTTP concurrent snapshot checks, artifact/installed performance, public cancellation and historical small-read attribution remain open.


## 2026-10-08 current snapshot-search HTTP concurrency gate

Evidence: [corrected acquisition](evidence/cpp-search-http-snapshot-v2-20261008T060500Z/README.md) (unavailable). Ordinary VJ source, VJ artifact, Node synchronous, and Node worker lanes all pass deterministic published/draft controls, 40 concurrent status writes, 400 concurrent searches and one final search per lane. Each response agrees on count, items, clamped pagination and expected identity. Both visible states were observed in every lane. No request errors occurred; all process groups exited normally with code zero. Execution inputs remained byte-identical, and the evidence archive has a SHA-256 manifest. Checker review confirmed all four original findings resolved.

Reproduction: `python3 scripts/benchmarks/check_vjblog_search_snapshot.py --gate-command docs/plan/evidence/cpp-search-snapshot-product-gates-v2-20261008T053424Z/reads-command.json --evidence <fresh-directory>`.

Request-interval overlap includes evidence capture and does not prove overlapping SQL transactions or commits. This qualifies focused W02 search-response consistency only; broader concurrent business mutations, uniqueness races, public cancellation, installed application generation and performance remain open. Initial acquisition `evidence/cpp-search-http-snapshot-20261008T060200Z/` is retained as unqualified diagnostic evidence.


## 2026-10-08 snapshot-search concurrency-16 result: failed performance floors

[Retained scored acquisition](evidence/cpp-search-snapshot-d14k-c16-score-20261008T061500Z/README.md) (unavailable) completed ten rounds, forty cohorts and 248,000 valid responses. Independent replay, retirement and final input identity checks passed. The two VJ labels are same-generation replicas. Across both replicas and both Node controls, 195/200 individual floors passed. Replica B startup failed in rounds 3 and 7 (ratios 2.4205/2.1116 and 2.5435/2.0882 against sync/workers); round 6 aggregate p95 versus workers was 2.1811. These failures are retained and not waived by medians.

Replica B medians/ranges: first-valid-health capture 86.518 ms (68.379–287.035); CPU 9.607118 ms/response (9.010172–14.003951); throughput 199.855 requests/s (103.902–223.898); aggregate p95 180.353 ms (157.889–424.933); peak RSS 70,328,320 bytes (68,534,272–74,956,800). Paired median ratios versus Node workers: startup 0.8475, CPU 1.0442, throughput 0.9601, p95 1.0151 and RSS 0.4673. Complete absolute controls and ratio ranges are archived.

Raw round-6 replica-B response completions contain a 359.888 ms gap while 15 requests remain in flight throughout; round-9 replica-B maximum gap was 36.024 ms. This establishes a stall interval, not its server/client/OS owner or CPU cause. The acquisition lacks synchronized client event-loop and host-pressure evidence sufficient to assign that gap. Startup phase and matched server/client evidence are required before a root-cause claim or implementation change.

## Mixed collector and ordinary-product protocol checkpoint

[Collector qualification](evidence/cpp-mixed-collector-qualification-20261008T064902Z/README.md) (unavailable) passes 19 fixture/persistence/replay tests with unchanged input identities. [Ordinary-product protocol acquisition](evidence/cpp-mixed-product-protocol-20261008T065154Z/README.md) (unavailable) passes VJ source/artifact and both Node lanes, 84 responses/four complete lifecycles/24 new audit revisions per lane, including post-shutdown state and raw-response replay.

This one-round acquisition lasts as little as 0.111268 seconds. Sustained-duration and repeated-round qualification are explicitly false. Its write p95 comparisons against Node synchronous exceed two and remain diagnostic failures; neither pilot throughput nor pilot ratios establish sustained performance. Next calibrate identical fixed counts for at least five seconds in the fastest lane, then freeze and score ten rounds. Other mutations, cancellation, installation and historical CPU attribution remain open.


## Expanded mixed-write correctness failure

The fixed 4-writer/12-reader, 100-cycle/100-read-repetition calibration fails ordinary VJ PATCH after 10,463 valid responses and 146 complete lifecycles: `evidence/cpp-mixed-duration-calibration-20261008T065449Z/`. This is retained failure evidence, not scored performance.

A separate native-ledger diagnostic reproduces PATCH failure and captures 41,557 admitted/retired jobs with zero dropped rows: `evidence/cpp-mixed-sqlite-failure-diagnostic-20261008T065810Z/`. Three native executions return SQLite code 5 with 107–119 ms wall time but less than 0.1 ms worker CPU. Two are nullable nontransactional execution and one is nullable transactional execution. This establishes native lock waiting; exact transaction/lease ownership still needs richer correlation, and the HTTP/native clocks are not retrospectively assumed identical.

At exactly the same configured counts, both Node synchronous and worker controls pass 14,000 responses, 400 lifecycles and 2,400 retained revisions each, including shutdown and independent raw-response/state/resource replay: `evidence/node-mixed-contention-controls-20261008T070040Z/`. Their phases are 24.407 and 22.716 seconds. These are unscored one-round controls, not performance acceptance.

The collector now requests graceful shutdown before bounded forced retirement on failure. Its 19 regressions pass again: `evidence/cpp-mixed-cleanup-regressions-20261008T070253Z/`. The diagnostic server exits zero and the original HTTP cohort remains failed. See [the owning-boundary audit](../design/vj-sqlite-mixed-write-admission-audit-2026-10-08.md). Correctness and error propagation must be resolved before scoring the expanded mixed workload.


## Mixed writer progress: narrowed root candidate

Native same-clock analysis disproves the simple whole-timeout stalled-owner hypothesis: while three contenders wait 107–119 ms, 121/129/124 commits succeed and roughly 2,000 other jobs finish. The first commit follows wait start by about 0.3 ms. There is one successful database-open job. Raw calculation is retained in `evidence/cpp-mixed-sqlite-failure-diagnostic-20261008T065810Z/contention-progress-analysis.json`; the archive manifest was refreshed to include this derived analysis.

The priority candidate is fair internal writer admission rather than a timeout increase or transaction batching alone. Architecture review is comparing asynchronous FIFO writer authority spanning transaction retirement and standalone writes, with authoritative SQLite statement classification for arbitrary row-returning SQL and unchanged concurrent read execution. No runtime fix, performance gain or final causal attribution is claimed yet.


## Fair writer ordinary-product qualification — 2026-10-08

[New binary qualification](evidence/cpp-fair-writer-product-20261008T074341Z/README.md) (unavailable) passes the guarded ReleaseFast build, 121 semantic commands, 1,116 expanded source/artifact/Node read responses and 32 write/fault cases. Recorded build inputs and the binary stayed unchanged.

The original four-writer/twelve-reader configuration now passes all four lanes: 14,000 valid responses, 400 complete lifecycles and 2,400 audit revisions each. Persistence before and after graceful shutdown, process retirement and independent replay pass. The previous failing generation remains archived; this new single-round acquisition qualifies the fixed workload, not general concurrency or public cancellation.

Performance remains incomplete. VJ source/artifact write p95 is 97.439833/98.119875 ms versus Node synchronous 42.765916 ms (2.278446/2.294348 times); both individual floors fail. Node worker write p95 is 113.443 ms. One-round timing is diagnostic and cannot establish stable acceptance. Ten-round equivalent measurement is next; no advantage in another metric offsets these failures. Installation, broader failure/lifecycle, concurrency-64 and historical small-read CPU attribution remain open.


## Fair writer ten-round mixed performance result — 2026-10-08

[Completed acquisition](evidence/cpp-fair-writer-mixed-ten-rounds-20261008T074744Z/README.md) (unavailable) passes all 40 cohorts, 560,000 validated responses, 16,000 business lifecycles and 96,000 audit revisions, including persisted state, retirement, final input identities and independent replay. The fixed expanded mixed workload is now qualified for this exact binary and application; earlier failure entries remain historical evidence.

Performance acceptance fails in 16 individual comparisons, all write p95 against Node synchronous: source seven of ten rounds and artifact nine of ten rounds. Failed ratios range 2.024793–2.438408. Source write p95 median/range is 99.637 ms [93.817,105.315]; artifact 102.495 ms [93.294,107.337]; Node synchronous 46.246 ms [41.312,57.012]; Node workers 112.829 ms [106.733,118.128]. All absolute metrics and per-round ratios are archived. Other metric floors passing cannot offset these failures.

The next confirmed performance symptom is sustained mixed-write latency, not native lock failure. Its cost owner is unknown until internal admission, transaction lifetime, native execution and host/language resumption are measured with explicit identities and clocks. Historical small-read CPU attribution, installation of this generation, public cancellation, concurrency-64 and broader platform/lifecycle acceptance remain open.


## Native mixed-write cost observation — 2026-10-08

[Instrumented ordinary-source acquisition](evidence/cpp-fair-writer-native-diagnostic-20261008T080510Z/README.md) (unavailable) passes 14,000 valid responses, 400 lifecycles, 2,400 revisions, graceful retirement and independent lane replay. Its server-bound native ledger admits/retires 61,208 jobs with no errors or dropped records. Input identities remain unchanged.

DbQuery admission-wait p95 is 25.708 ms versus 0.013 ms worker-queue p95; nullable query admission-wait p95 is 18.276 ms versus 0.008 ms worker-queue p95. Commit native-wall p95 is 11.794 ms; standalone nullable execution is 11.974 ms. Summed native wall exceeds native CPU for those committing operations. These observations distinguish stages, not HTTP critical paths or SQL/transaction owners. Admission currently combines connection/writer eligibility, and publication excludes subsequent language resumption. All phase calculations and bounded cross-clock samples are retained. Add explicit transaction/lease/SQL identities before selecting a new scheduling mechanism; no causal durability or request attribution is claimed.


## SQL/owner identity product and diagnostic checkpoint — 2026-10-08

[New ordinary product](evidence/cpp-database-identity-product-20261008T083026Z/README.md) (unavailable) passes guarded ReleaseFast build, unchanged source hashes, 121 semantic commands, 1,116 equivalent reads and 32 write/fault cases. [Instrumented fixed mixed workload](evidence/cpp-database-identity-native-diagnostic-20261008T083148Z/README.md) (unavailable) passes 14,000 responses, 400 lifecycles, 2,400 revisions, retirement and replay. Its complete ledger contains 61,208 tasks, 25 SQL identities and 5,201 owner acknowledgements with consistent origin and lease bindings.

Writer-authority wait p95 is 1.516 ms, while several write precondition point lookups wait 17–21 ms at connection admission despite approximately 0.03–0.04 ms native execution. The 2,400 shared search executions consume 91.013% of recorded native thread CPU. This locates costs within the diagnostic, not HTTP critical paths or the Node differential. Compare matched Node SQL boundaries and VJ connection reacquisition before selecting batch/scheduling changes. Cleanup success is unobserved by retirement receipts. No scored performance, installation or broad lifecycle qualification transfers to this changed binary; historical small-read CPU attribution remains open.


## Shared connection obstruction and Node boundary audit — 2026-10-08

[Retained current-source and same-clock audit](evidence/cpp-node-database-boundary-audit-20261008T084147Z/README.md) (unavailable) confirms a substantial resource obstruction: selected mutation-related point-query admission waits overlap search execution on both configured connection slots for 41.51–51.43% of their independently summed wait intervals. At least one search overlaps 80.29–86.04%. Both-slot search intervals lie inside captured lease lifetimes and resolve to the same pool. One-slot overlap is not exclusive cause; no HTTP p95 fraction is inferred.

Node synchronous database helpers execute SQLite before Promise.resolve; its worker mode queues each call and batches core transaction steps. VJ uses two shared connection slots and individual native statement jobs, retaining transaction leases across awaits. These are verified source facts. Node native per-statement counts and the exact VJ synchronous-facade lowering remain next investigation; no runtime change or Node-specific causal improvement is claimed. Compare general synchronous/batch/admission designs with fairness and lifecycle contracts rather than SQL-prefix or route-specific shortcuts.


## Active async facade and new paired CPU profile — 2026-10-08

[Facade audit](evidence/cpp-active-db-facade-audit-20261008T084628Z/README.md) (unavailable) verifies installed std.db bytes match engine/stdlib/std/db.vj. The selected API returns Task and the active postMutationRoutes explicitly await it; legacy integer-handle synchronous sources are not the current owner. A hidden synchronous-to-asynchronous lowering defect is not established.

[New paired native profiles](evidence/cpp-database-identity-paired-profile-20261008T084556Z/README.md) (unavailable) pass three fixed 6,200-response lanes, database/input identity checks and graceful profiler/server retirement. Request-phase sampled running CPU is 9.103/8.679/8.427 ms per response for VJ/Node synchronous/workers. sqlite3_step inclusive share is 96.93/97.00/97.58%; native leaf rankings align. Node higher-level backtraces are largely unsymbolized and retained as unknown. These are diagnostic samples, not scored performance. The historical small-read CPU ratio remains a separate unproven attribution, and the new mixed-write admission stall is not explained by substituting this read profile.


## Matched lightweight application CPU profile — 2026-10-08

[Current focused CPU acquisition](evidence/cpp-light-read-paired-profile-v2-20261008T090032Z/README.md) (unavailable) validates 100,000 responses per lane (metadata and page detail), database/input identity and normal retirement across VJ and both Node modes. Recorded rate limits include readiness headroom. Sampled running CPU per response is 50.13/39.86/51.61 microseconds for VJ/synchronous/workers. This is diagnosis only, not a new scored or historical ratio.

VJ program execution and continuation regions each contain approximately half of observed running CPU; host dispatch is 15.10%, SQLite step 14.34% and invocation-site 9.08% inclusive. Regions overlap, and Node JIT/other unknown stacks prevent treating VJ region weight as excess CPU. The historical 1.402–1.487 ratio is not reproduced or numerically attributed by this changed two-route/data/product acquisition. Expanded mixed-write admission/latency remains the primary confirmed failing performance symptom.

## Database budget candidate rejection (2026-10-08)

The separate bounded worker/connection policy passed five sanitizer component gates and ordinary semantic/read/write-fault product gates, then failed the first unchanged mixed source cohort with HTTP 500. No ten-round performance score was run. The instrumented reproduction identified one short standalone read returning `SQLITE_BUSY` after 111.275 ms with 0.026792 ms native CPU; competing transactions overlapped its wait. Exact lock-holder and prepare-versus-step attribution remain unknown. The candidate was retired and immediate-prechange C++ source restored. Mixed correctness and write-p95 acceptance remain open.

Evidence: [candidate admission rejection](evidence/cpp-database-budget-product-20261008T091727Z/acceptance.json) (unavailable), [native failure attribution](evidence/cpp-database-budget-failure-diagnostic-20261008T091937Z/failure-attribution.json) (unavailable), [candidate retirement](evidence/cpp-database-budget-product-20261008T091727Z/candidate-retirement.json) (unavailable).

## Native failure boundary qualification (2026-10-08)

A reviewed C++ native-error phase extension and corrected component tests now distinguish native preparation, binding, step, release and transaction-control rejection. Three selected sanitizer components passed; retained full rows and window exemplars authenticate the extension. A reconstructed rejected budget generation passed ordinary semantic/read/write-fault gates, then failed mixed diagnosis at a standalone search sqlite3_step with SQLITE_BUSY (114.053 ms wall, 0.190250 ms CPU). Four commits overlapped this interval; exact lock-holder causality remains unknown. Failed acquisition explicitly skipped response/persistence replay. No ten-round score or performance gain is accepted. The reconstructed budget was retired; ordinary source construction is restored to two workers.

Next design: [SQLite read waiting and handoff](../design/vj-sqlite-resumable-read-ownership-2026-10-08.md). It separates transaction authority from operation ownership and native conflict scheduling. It remains a proposal requiring executable cancellation, resumption, deadline and handoff evidence before product integration.

Evidence: [phase boundary](evidence/cpp-native-error-phase-diagnostic-20261008T092703Z/native-phase-check.json) (unavailable), [native attribution](evidence/cpp-native-error-phase-diagnostic-20261008T092703Z/failure-attribution.json) (unavailable), [component gates](evidence/cpp-native-error-phase-components-20261008T092432Z/corrected/result.json) (unavailable).

## Reader-drain experiment rejected (2026-10-08)

Both ordinary product generations passed semantic/read/write-fault gates and one four-way mixed correctness/replay round. Neither passed write p95 against Node synchronous: two-worker drain source/artifact ratios were 2.333646/2.273504; bounded four-worker composition ratios were 3.444685/3.388325. No ten-round score was started, and no sustained performance claim is admitted.

The complete composition diagnostic authenticates the same 61,208 native jobs and exact operation/SQL/parameter-arity/transaction-context counts as the earlier baseline diagnostic. Writer reservation-to-binding p95 grew from 0.064 to 14.136 ms. This falsifies waiting for every read lease as a sufficient latency solution. Exact per-request causality and native busy-handler sleep duration remain unmeasured. The rejected drain and budget composition are removed from current C++ source; independent terminal-unusable-slot and native-error-phase corrections remain, with fresh retained-source component verification.

Evidence: [two-worker replay](evidence/cpp-reader-drain-product-20261008T093802Z/mixed/replay.json) (unavailable), [composition replay](evidence/cpp-reader-handoff-budget-product-20261008T094831Z/mixed/replay.json) (unavailable), [owning phase costs](evidence/cpp-reader-handoff-budget-diagnostic-20261008T095459Z/handoff-cost-comparison.json) (unavailable), [exact native work counts](evidence/cpp-reader-handoff-budget-diagnostic-20261008T095459Z/native-work-count-comparison.json) (unavailable), [retirement](evidence/cpp-reader-handoff-budget-product-20261008T094831Z/candidate-retirement.json) (unavailable), [retained correction](evidence/cpp-unusable-slot-retained-20261008T100422Z/result.json) (unavailable).

The selected replacement is [owned resumable read waiting](../design/vj-sqlite-resumable-read-ownership-2026-10-08.md), with explicit statement/lease cleanup and timer ownership. Current-source product performance remains unmeasured after candidate retirement; old generation scores are not transferred.

## Owned query and host wakeup component checkpoint (2026-10-08)

The canonical query frame now owns its compiled-statement borrow and connection lifetime across eligible step-BUSY resumption. Pool retirement transfers unfinished frames to native cleanup before reuse. The polling guard is published before native execution, so it prevents writer binding during the poll as well as while an eligible read is parked; its admission cost remains unmeasured. Completed reads do not impose the rejected whole-lease drain barrier.

[Five query/pool component gates](evidence/cpp-owned-query-components-20261008T103603Z/result.json) (unavailable) passed with ASan/UBSan. [Host timer and existing service gates](evidence/cpp-host-wakeup-components-v4-20261008T104340Z/result.json) (unavailable) passed all three selected tests with ASan/UBSan. Host wakeups are replaceable one-shot timers owned by registered completion sources. Expiry, cancellation and source removal retire their native handles. The first unreferenced-timer candidate timed out; its [failure record](evidence/cpp-host-wakeup-components-20261008T103956Z/result.json) (unavailable) is retained. The counted replacement avoids the selected event backend's mismatched fallthrough-close accounting. Timer construction failure handling was repaired at the native constructor. Linux epoll runtime and injected allocation/descriptor failures remain unverified.

Product integration remains incomplete: SqliteWorkerQueue still invokes the blocking query facade, and DatabaseTaskService does not yet retain parked requests, schedule retries, enforce their budgets, or publish per-attempt timing. No new source/artifact mixed cohort or ten-round score exists for these changes. Startup, throughput, write p95, CPU and memory ratios for this generation are **unknown**. The next action is worker/service integration with cancellation, deadline and shutdown tests, followed by the ordinary product gates and unchanged mixed calibration.

## Cooperative execution product results and narrowed admission (2026-10-08)

Worker/service integration now retains the same query frame and lease across eligible BUSY, releases native workers while parked, bounds cumulative parked waiting, and holds cancellation work until native retirement acknowledgement. Nine selected ASan/UBSan components pass. Actual full/window fixture observations authenticate resumption; the intentionally premature DbOpen Task settlement remains explicitly incomplete and is distinguished from acquisition defects. Ownership and SQL dictionary accounting pass strengthened independent validation.

The first ordinary product passed 121 semantic commands, 1,116 literal reads and 32 write/fault cases, then crashed after 5,954 valid mixed responses. The crash UUID matches that binary. A deterministic red regression identified stale kqueue ready-batch entries after timer close; the owning native close path now invalidates those entries before freeing poll storage. Timer/host/service regression gates pass. That failed cohort remains unqualified and unreplayed.

Two subsequent ordinary generations pass all correctness gates and one unchanged four-way mixed round with independent replay each. Each round contains 56,000 valid responses, 1,600 lifecycles and 9,600 audit revisions. Neither satisfies the write-p95 floor; no ten-round score was started.

| Exact generation | Source write p95 | Artifact write p95 | Node sync write p95 | Source / Node sync | Artifact / Node sync |
|---|---:|---:|---:|---:|---:|
| Cooperative query with whole-poll writer barrier, `d1d756badffe...` | 114.368 ms | 113.399 ms | 50.729 ms | 2.254495 | 2.235384 |
| Actual-BUSY writer handoff, `d89686fdc9c5...` | 104.439 ms | 106.417 ms | 41.828 ms | 2.496892 | 2.544189 |

All other applicable floors pass these individual paired rounds. Startup is the measured combined launch-to-first-valid-health-capture interval, including evidence I/O; separate listen readiness is not measured. Source/artifact generation scores are not transferred. The lower absolute VJ latency in the second acquisition is not proof of sustained improvement, and its Node-relative write floor remains failed.

The current admission boundary protects published BUSY or exceptional-cleanup hazards, not every active native read poll. A deterministic test verifies writer BEGIN on a spare connection while a normal read computes; actual BUSY/FIFO, timeout, cancellation and cleanup obligations remain. This corrects an overly broad resource barrier but does not solve the goal. Remaining priority is fresh attribution and independently bounded worker/connection budgets, followed by unchanged calibration. Retiring native leases before managed publication is a separate candidate and has not been combined with these acquisitions.

Evidence: [component observations](evidence/cpp-cooperative-query-observation-v3-20261008T105900Z/auxiliary-recheck-result.json) (unavailable), [native crash attribution](evidence/cpp-cooperative-query-product-20261008T105932Z/native-crash-attribution.json) (unavailable), [native close regression](evidence/cpp-native-timer-retirement-green-20261008T111222Z/result.json) (unavailable), [cooperative round](evidence/cpp-cooperative-query-product-v2-20261008T111351Z/calibration-analysis.json) (unavailable), [narrow admission components](evidence/cpp-busy-only-admission-components-20261008T112605Z/result.json) (unavailable), [current round](evidence/cpp-busy-only-admission-product-20261008T113042Z/calibration-analysis.json) (unavailable).

## Independent budgets rejected; authenticated native-cost comparison (2026-10-08)

The [four-worker/four-slot ordinary product](evidence/cpp-independent-budget-product-20261008T115154Z/calibration-analysis.json) (unavailable) passes semantic/read/write-fault correctness and four-way mixed replay: 56,000 valid responses, 1,600 lifecycles and 9,600 revisions. Source/artifact write p95 is 125.177/139.809 ms versus Node synchronous 47.886 ms, ratios 2.614056/2.919634. Other applicable one-round floors pass. This candidate fails; no ten-round score was started. The hardware-hint policy and unused implementation were removed from current C++ source. Independent constructor budgets remain, with explicit ordinary two-worker/two-file-slot defaults. Rust is unchanged.

[Authenticated instrumented source comparison](evidence/cpp-two-slot-cooperative-diagnostic-20261008T120531Z/cost-comparison.json) (unavailable) validates 14,000 responses and persistence replay per generation, identical 61,208 logical native jobs and all qualified input pins. Native attempts rise from 66,328 to 78,001; summed parked intervals from 8,307.684 to 23,811.296 ms. Writer grant/binding p95 is 3.894/1.807 ms for two slots and 19.958/9.315 ms for four. Single-attempt worker queue p95 is 0.011/0.012 ms and final-attempt delivery 0.101/0.149 ms. No exclusive HTTP critical-path attribution or scored concurrency improvement is admitted.

Short two-slot post/category lookups have 28.799/26.186 ms admission p95 versus 0.115/0.132 ms final-attempt delivery. These costs prioritize investigation of shared connection admission, BUSY handoff and repeated dependent requests. They do not prove that one specific scheduling mechanism resolves the request tail. Current retained source passes [five freshly rebuilt sanitizer component gates](evidence/cpp-two-slot-cooperative-diagnostic-20261008T120531Z/retained-components/result.json) (unavailable). Product performance after default retirement and ten-round acceptance are still unmeasured. Next establish request-to-native lineage and admission reason attribution before selecting the next architecture experiment.

## Request-native lineage qualifies mixed-source diagnosis (2026-10-08)

Internal immutable creation keys now propagate from observed HTTP dispatch through scheduler descendants and external native tasks. Await does not reparent existing shared tasks. Full database rows/window exemplars expose optional request-origin fields; separate HTTP records mark dispatch and successful response handoff, not client receipt. The diagnostic output rejects cross-process append reuse; disabled tracing performs no observation I/O or clock reads. Rust and public VJ semantics are unchanged.

[Fresh product correctness](evidence/cpp-request-lineage-product-20261008T122257Z/acquisition-state.json) (unavailable), binary `23c293f9ee60...`, passes 121 semantic commands, 1,116 source/artifact/Node response checks and 32 write/fault cases. [Twelve sanitizer component gates](evidence/cpp-request-lineage-components-v2-20261008T122154Z/result.json) (unavailable) and enabled ordinary/wrapper/rejection HTTP fixtures pass. These checks do not establish new scored performance.

[The joined mixed diagnostic](evidence/cpp-request-lineage-diagnostic-20261008T122546Z/lineage-check.json) (unavailable) passes 14,000 valid responses and persistence replay, reconciles 14,002 HTTP windows and 61,204 associated native jobs, and preserves four startup/close jobs as unknown origin. No associated job retires after response handoff. All original workload and fresh read/write pins are authenticated before adding new identities.

For the 2,800 unchanged mutation requests, instrumented server-window p95 is 106.265 ms. The slowest 141 requests have single-attempt admission median 94.396 ms and native CPU median 0.931 ms. [Context analysis](evidence/cpp-request-lineage-diagnostic-20261008T122546Z/wait-context-summary.json) (unavailable) places most observed tail admission in standalone reads: median 90.167 ms, versus 0.088 ms BEGIN and 0.005 ms pinned-transaction admission. Separate medians cannot be added, and these observations do not isolate the Node differential or exclusive HTTP critical paths. They prioritize repeated standalone connection reacquisition and continuation scheduling for the next owning design. Four-lane uninstrumented calibration and ten-round acceptance for this generation remain unmeasured.
