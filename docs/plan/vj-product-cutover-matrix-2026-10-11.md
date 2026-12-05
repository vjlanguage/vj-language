# VJ Product Cutover Matrix

This matrix records the current replacement boundary. It deliberately separates
retiring the historical strategy selectors from proving that every product
surface is complete on the maintained component runtime.

## Decision

The former five execution implementations are retired historical owners, but
their execution mechanisms remain part of the replacement design as tiers over
one semantic package and runtime contract. They are not five mutually
incompatible product backends that Express or VJ Blog select at startup. The
maintained semantic path is one path, with tier promotion inside it:

```text
vj run app.vj
  -> compiler admission
  -> CheckedComponentProgram
  -> ComponentProductSession
  -> ComponentJobRuntime / ComponentJobScheduler
  -> baseline -> native/optimized/trace tiers when admitted
```

The product must not regain five semantic owners, compatibility adapters, or
benchmark-only execution paths. Tier choice belongs to the package manifest
and runtime policy described in [the tiered package design](../design/vj-tiered-package-runtime-2026-10-11.md).

## Surface status

| Surface | Current owner | Cutover status | Evidence and remaining gate |
| --- | --- | --- | --- |
| Ordinary CLI source path | `src/main.cpp` and `engine/cpp/src/cpp_product_runner.cpp` | **Routed; smoke-verified** | The launcher creates `ComponentProductSession`; the old C++ `CheckedProgramSession`, `CheckedSourceSubmission`, `ExecutionSession`, and `SessionExecutionSlots` owners have been removed from maintained source. The Rust `ExecutionSession` trait belongs to a separate Cargo scope. The maintained `hello.vj` smoke path now uses typed `std.io` and completes through the component engine. |
| Build and release identity | `build/runtime.zig`, release staging scripts | **Routed** | The only product identity is `component-runtime` with startup policy `component`. Release and staging checks reject the retired selectors. |
| Express-shaped HTTP workload | `benchmarks/http/vjExpressBenchmarkServer.vj`, `examples/demos/expressDemo.vj` | **Correctness gate passed; performance acceptance deferred** | The maintained HTTP cutover gate finds no retired imports and passes source/program health, path-parameter JSON, POST JSON echo, invalid-JSON `400`, explicit `404`/`405` route errors, response headers, async continuation state, allocation pressure, rejection, captured middleware dispatch, and clean termination. Earlier shape measurements are retained as historical evidence only. They were acquired before the full replacement gate was closed and must not be used as current startup, throughput, p95, CPU, or memory acceptance. |
| VJ Blog API | `vjblog/api.vj` and its reachable `vjblog/src` closure | **Correctness gate passed; initial source/artifact performance thresholds passed** | The API closure uses typed schema/database and the component HTTP boundary. The VJ Blog GA gate passes native build, release inventory, client, clean-machine, schema lifecycle, publish-worker, host effects, real HTTP, JWT/security, and Linux-container checks; its async source/program route gate also passes success, rejection, and abort cleanup. Ten-pair source and checked-program cohorts now pass the initial startup, throughput, p95, CPU/response, and RSS thresholds. Authenticated mutation/background-work differential coverage and longer promoted-runtime lifecycle coverage remain open; the public-read route set is now covered by a ten-pair source cohort. |
| Component scheduler and execution tiers | `engine/cpp/include/vj/component_job_scheduler.hpp`, `component_job_frames.hpp`, and `component_execution_tiers.hpp` | **Representative product integration passed; broader language coverage continues** | Guarded tests cover queue, direct call, Await, spawn, environment/shared-cell capture, native operations, allocation-failure cleanup, standalone worker cancellation, and one immutable program flowing through typed-slot, eager native baseline/AOT, optimized native, asynchronous JIT publication, and guarded trace preparation. Product gates now exercise source/program HTTP, captured middleware, database workers, host effects, and clean shutdown through this owner. Source lowering now follows the admitted entry and global-initializer closure while semantic admission still checks every transitive body. Broader language and platform coverage remains separate from representative product cutover. |
| Standard library and host services | `engine/stdlib`, C++ host implementations | **In progress** | The old Express package is retired. The maintained `std.http`, `std.httpRouter`, database, JSON, filesystem, and crypto surfaces still need full semantic coverage for the representative products. The component product owns crypto through its host executor; the retired project-owned C++ crypto facades, modern UUID bridge, and mbedTLS vendor runtime are excluded from that link graph. Product code must use typed `std.io`; the legacy global variadic I/O declarations are excluded from the component semantic environment. Host capabilities are now materialized only when their authenticated signatures are present; programs without environment operations no longer capture a process-environment snapshot during binding ([design record](../design/vj-component-lazy-host-capabilities-2026-10-11.md)). The component CFG now represents and executes binary64 literals, arithmetic, unary negation, basic ordering/equality comparisons, scalar `+=`/`-=`/`*=`/`/=`/`%=`, prefix/postfix increment/decrement through checked Place ownership, integer `start..end`/`start..=end` loops with explicit bounds, and C-style `for` loops with loop-local scope; other execution owners still require explicit opcode coverage. VJ Blog now has a source/program host-effects gate covering asynchronous filesystem effects, byte values, SHA-256, Ed25519 signing and cleanup; the schema lifecycle gate covers idempotent bootstrap, readiness, rollback, commit, reconnect, and error recovery. The ordinary CLI now exposes a fail-closed semantic-interface hydration boundary using the build's `VJ_SEMANTIC_INPUT_FINGERPRINT`; the matching producer is `vj build <entry.vj> --emit semantic-pack -o <pack.vjsi>` with an authenticated dependency aggregate. The focused source-fallback/promotion and relocated installed-pack checks pass on the current ReleaseFast component product; complete release staging and clean-machine package validation remain separate gates ([design record](../design/vj-semantic-interface-startup-boundary-2026-10-11.md)). These are boundary gates, not full host coverage or performance evidence. |
| Performance acceptance | Ordinary source and checked-program artifact paths | **Initial thresholds passed for VJ Blog source and checked-program cohorts; broader acceptance continues** | The replacement correctness gate is closed for the representative VJ Blog workload. Ten alternating VJ/Node pairs at concurrency 1, 4, and 16 passed response validation and the initial startup, throughput, p95, CPU/response, and RSS thresholds in the source and checked-program cohorts. Evidence is retained under `docs/plan/evidence/semantic-pack-host-contract-20261011/`. Express-shaped coverage, authenticated mutation/background-work differential coverage, promoted-runtime lifecycle coverage, and longer multi-workload acceptance remain open; the measured VJ Blog public-read route set is covered. |

## Acceptance gate before benchmarking

Do not run or publish a new Node comparison until all of the following are
true for both the Express-shaped workload and VJ Blog:

1. The ordinary `vj run app.vj` path uses `component-runtime` from source to
   process shutdown.
2. No retired package, selector, legacy session, or compatibility adapter is
   reachable from the product entry closure.
3. HTTP status, headers, bodies, errors, database lifecycle, background work,
   and shutdown behavior pass representative correctness tests.
4. Component scheduler ownership, cancellation, collection, indirect calls,
   native effects, and host effects have explicit passing gates.
5. Only then are cold-source, artifact-start, and steady-state Node comparisons
   acquired under the benchmark contract.

Until this gate passes, the performance fields in the progress scoreboard are
`unknown` for the replacement generation. A previous measurement must not be
reused as evidence for a changed product path.

## Current conclusion

The historical five-strategy selector has been removed, and the representative
Express-shaped and VJ Blog product paths pass the replacement correctness and
lifecycle gates. The obsolete `CheckedProgramSession` facade has also been
removed and its artifact regression migrated to the component product owner.
The retired `StrategyCallExecutor` implementation and strategy-only tests are
also deleted; no strategy selector remains in the maintained C++ source graph.
This means the five old execution owners were retired and their mechanisms are
being reimplemented as coordinated tiers, not that five independent backends
should be restored behind selectors. The retained Node comparisons belong
to earlier representative generations and are not current acceptance evidence.
Initial source and checked-program performance cohorts are now measured after the
representative replacement gate. Broader route, tier, lifecycle, and platform
acceptance remains open; these results must not be generalized beyond their
recorded workloads.

## 2026-10-11 verification

The physical retirement pass removed the unreachable five-strategy execution
sources and their supporting scalar ABI, native-codegen, trace-codegen,
continuation, and strategy-provider files. The maintained direct-code build now
contains only executable memory and the component baseline owner. The product
owner check rejects reintroduction of the retired source set. This is source
closure evidence; it does not claim complete language or standard-library
coverage.

The guarded full test entry passed, including the maintained component scheduler
queue, direct-call, Await, spawn, environment/shared-cell, native-operation, and
component product session gates. The VJ Blog GA gate passed native build, release
inventory, client checks, clean-machine startup, real HTTP API behavior, JWT
integration, security checks, and the Linux-container client/runtime gate. The
retired native benchmark lane was not used. Earlier source/program baselines
were acquired separately through the ordinary product path and are archived in
`evidence/http-replacement-baseline-20261011/`. They remain historical evidence
while physical old-runtime cleanup is in progress and must not be reused as
final acceptance for the current generation.

The current HTTP shape acquisition contains five rounds of 400 validated
requests at concurrency 1, 4, and 16 for Node, source, and checked program.
The current VJ Blog acquisition contains ten paired rounds of validated
public-read requests at concurrency 1, 4, and 16 for source/program and the
Node control. The reports retain absolute startup, throughput, p95,
CPU-per-response, RSS, response-validation, and shutdown observations; their
paired summaries record the corresponding ratios and confidence ranges. See
the [VJ Blog source report](evidence/semantic-pack-host-contract-20261011/vjblog-source-scored-20261011.json) (unavailable)
and [VJ Blog checked-program report](evidence/semantic-pack-host-contract-20261011/vjblog-program-scored-20261011.json) (unavailable).

The maintained async route contract also passed source and checked-program
lanes after migrating its fixture and negative type contract to `std.http` and
`std.httpRouter`. The obsolete native LLVM frame-bridge check is no longer an
active product gate; its implementation is retained only as historical evidence.

The VJ Blog schema lifecycle product contract now passes both ordinary source
execution and a checked program artifact. It exercises idempotent schema
bootstrap, readiness after reconnect, transaction rollback, commit persistence,
invalid-query failure, and recovery after the failure. The contract is included
in the VJ Blog GA gate; it is not a performance measurement.

The Linux container substitute now installs the locked client dependencies with
bounded network settings (`--fetch-timeout=5000`, zero retries, and a container
timeout). The macOS and Linux client distribution hashes match, and the full
VJ Blog GA gate passes. This removes the prior unbounded `npm ci` wait without
changing the product workload.

The background publish worker now has a current source/program product
contract at `vjblog/tests/integration/publishWorkerProductContract.vj`. It
exercises due scheduled publication, future-task retention, idempotent second
execution, and database reconnect through `std.db`; it is included in the GA
gate. The old `testAdminPublishWorker.vj` fixture remains historical because it
depends on the retired configuration and database APIs.

The worker-loop contract now also runs the ordinary source and checked-program
entries as long-lived processes. It verifies timer and database effects, sends
`SIGTERM`, and requires scheduler cancellation and clean process exit. The
component product session now owns this standalone cancellation boundary for
non-HTTP async entries. This is lifecycle evidence, not performance evidence.


The semantic-pack promotion check now passes both source fallback and an
authenticated interface-pack run through ordinary checked execution. Promotion
reparses the authenticated source into the existing module owner, restores
function bodies, and updates importer bindings without introducing a second
owner. Installed release-package validation remains a separate gate.

The Node-class capability registry was corrected to reference the maintained
component HTTP transport. Its body-limit and client-abort rows now point to the
current transport contract and fixture instead of the retired VM decoder; the
registry reports five open capability rows rather than seven. This closes an
acceptance-tool ownership defect and does not claim Node performance parity.

The profiling row now has an executable malformed-trace fixture in addition
to the component VM and checked-artifact startup-trace check. The fixture rejects unknown schemas,
missing required phases, non-numeric durations, and invalid JSON. The negative
reader contract and the positive startup contract both run against maintained
product paths; this row is now observed. The trace is diagnostic evidence and
does not claim Node.js performance parity.

The maintained component HTTP path exposed a lifecycle bug during rejection
testing. A rejected handler task reached the scheduler terminal callback with
an already-settled task, but the coordinator treated that task rejection as a
coordinator failure and closed the whole server. The terminal boundary now
converts rejected handler tasks into the ordinary HTTP 500 response while
keeping the listener alive. The component transport also emits the shared
`listener.ready` startup event at the successful bind boundary. The VJ Blog
async route gate passes source and checked-program lanes for success, rejection,
abort cleanup, and clean shutdown after this fix.

## Current acceptance update: authenticated mutation and lifecycle

The ordinary VJ Blog source lane now has a ten-pair authenticated category-edit
comparison with exact response, header, and persistence validation. Median
VJ/Node ratios are 0.894x ready time, 0.937x throughput, 1.053x p95,
0.929x CPU per validated response, and 0.746x end RSS; all initial thresholds
pass. The publish-worker, worker-loop cancellation, host-effects, and complete
VJ Blog GA gates also pass for source and checked-program paths. Remaining
acceptance is longer promoted-runtime performance, explicit invalidation and
fallback coverage under load, and a current Express comparison.

## Express-shaped runtime evidence

The maintained Express-shaped fixture now has five-round source and checked
program comparisons at concurrency 1, 4, and 16. All correctness and shutdown
checks passed; every measured startup, p95, CPU-per-response, RSS, and
throughput ratio met the initial threshold. This is a representative HTTP
fixture and remains separate from the full VJ Blog application evidence.
