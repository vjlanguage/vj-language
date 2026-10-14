# VJ Runtime and Express Competitiveness Batch Tasks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Historical archive through Stage12.202. This file preserves checkpoint
> evidence but is not an active task-selection authority. Use
> `../vj-runtime-node-competitive-batch-tasks-2026-08-26.md` for P0-P7 order.

**Status:** In progress — VJ Runtime Superset Program active; baseline,
artifact, managed-handler, async-IO, and clean-package gaps remain
**Updated:** 2026-08-31

**Matrix authority:**
[`vj-runtime-node-competitive-engine-matrix-2026-08-26.md`](../vj-runtime-node-competitive-engine-matrix-2026-08-26.md)

The batches close the gap between the current source-driven VJ runner and a
production application runtime. A batch is complete only when its focused
implementation, benchmark, correctness, and documentation evidence pass.

## VJ Runtime Superset Program — master execution checklist

### Program intent

VJ is not being reduced to a Node.js clone. The target is a runtime superset:

1. Every Node-class server capability required by a serious application must
   exist in VJ with a documented semantic contract.
2. Java/.NET-style prepared artifacts, tiered execution, profile-guided
   optimization, and startup reuse must be first-class VJ product paths.
3. Go/Rust-style reproducible, self-contained, low-friction application
   distribution must be available for production deployments.
4. Rust-inspired ownership, borrowing, explicit mutation, `Option`/`Result`,
   algebraic state, and trait-style abstraction may be adopted where they
   improve VJ resource safety and optimization, without forcing ordinary VJ
   application code to become a lifetime-annotated systems language.
5. VJ-specific capabilities must remain explicit: startup images, native
   artifacts, controlled GC, C ABI/C++ runtime ownership, actor/task
   isolation, and durable workflow recovery.

This program is the umbrella for the existing VJ-ENG batches. It does not
replace the matrix authority below; it defines the order in which the matrix
cells and runtime work must be closed. A source fixture, synthetic sidecar,
isolated helper benchmark, or environment flag is not product evidence unless
the same capability is observed on the real VJ application path.

### Non-negotiable execution rules

- [ ] Keep four performance lanes separate in every report: compiler/launcher,
  source-process startup, prepared/native-process startup, and steady-state
  request execution.
- [ ] Never claim that a faster native microbenchmark proves faster `vj run`.
- [ ] Never claim that a warm cache is a startup image.
- [ ] Never claim that a baseline compiler is a production optimizing JIT.
- [ ] Never claim that an HTTP route plan is ordinary handler lowering until a
  real source handler reaches the route through the same application graph.
- [ ] Never use compatibility wrappers, fallback helper calls, or duplicated
  framework implementations to conceal an owning compiler/runtime defect.
- [ ] Every task must name its owning source layer, focused fixture, command,
  observed output, and remaining external boundary.
- [ ] Every optimization must retain VM/native semantic parity, GC safety,
  exception/error parity, debugger/profiler visibility, and graceful shutdown.
- [ ] Every artifact must have compiler version, runtime ABI, stdlib ABI,
  target, capability, source, dependency, and format fingerprints.
- [ ] Clean-machine package installation is a release gate, not a follow-up
  convenience check.

### Capability definition of done

A capability is closed only when all of the following are true:

- [ ] Language or runtime contract is written first.
- [ ] The owning implementation is changed directly at parser, semantic,
  IR, VM, runtime, native, module, or package boundary.
- [ ] Positive and negative source fixtures exist.
- [ ] VM and native behavior are both checked where the capability applies.
- [ ] Cold, warm, invalidated, and failure paths are tested as applicable.
- [ ] Real application evidence exists in addition to synthetic unit evidence.
- [ ] No forced shutdown, hidden compiler rebuild, stale cache reuse, or
  silently changed fallback path is present.
- [ ] The matrix row is updated with raw artifact references and bounded claims.
- [ ] The task is independently committed before the next task begins.

### Superset architecture map

```text
VJ source
  -> incremental compiler / compiler daemon
  -> authenticated module interface + IR + bytecode cache
  -> baseline VM execution
  -> real feedback sampling
  -> optimizing JIT with OSR and deoptimization
  -> portable prepared application image
  -> native AOT / PGO artifact
  -> fast process startup

Ordinary VJ objects -> GC
External resources -> ownership / RAII / explicit close
HTTP request frame  -> owner-local borrow view
async task          -> explicit suspend/resume and sendability rules
errors             -> Result / Option contract
state machines      -> enum + pattern matching
abstractions        -> trait + static specialization where possible
deployment          -> self-contained vjapp/native artifact
```

## Program P0 — Freeze the product contract before more optimization

### VJ-RUNTIME-SUPERSET-P0-01 — Freeze execution modes

- [x] Define and document the semantic difference between `vj run`,
  `vj prepare`, `vj start`, `vj build`, and `vj native`.
- [x] Define which commands may read source files at startup.
- [x] Define which commands may invoke the compiler process.
- [x] Define which commands may write mutable cache state.
- [x] Define the expected behavior when a cache, image, artifact, compiler,
  runtime, or target fingerprint is invalid.
- [x] Add a CLI contract fixture covering all modes and invalid combinations.
- [x] Evidence gate: one clean process trace per mode, with source parse,
  semantic analysis, module compilation, image load, VM initialization, main,
  and listener phases separately visible.

#### P0-01 execution-mode semantics checkpoint — 2026-08-31

The accepted contract is [`docs/design/vj-runtime-execution-modes-contract-2026-08-31.md`](../../design/vj-runtime-execution-modes-contract-2026-08-31.md).
It records the current CLI spellings and explicitly keeps the semantic mode
names separate from top-level commands: `run` is development VM/cache
execution, `prepare` is build-time prepared-image production, `start` is
artifact startup, `build` produces bytecode/native artifacts, and `native` is
the native-AOT build lane. The unimplemented spellings `vj prepare`, `vj
start`, and `vj native` fail closed; they are not aliases or fallbacks.

Focused evidence: `python3 scripts/checks/runtime/check_vj_runtime_execution_modes.py` passed. The same
`tests/misc/testVmNativeParityCore.vj` source produced `2` and `4` through VM
`vj run` and through a separately built native executable. The check also
observed non-zero `Unknown command` failures for all three unimplemented
spellings and rejected `prepared-startup-image` without its required explicit
state/initializer selection. The remaining P0-01 startup phase, compiler,
cache-write, and invalidation gates remain open.

#### P0-01 source-read boundary checkpoint — 2026-08-31

The execution-mode contract now makes source access an observed startup rule:
source `vj run` and build/prepare may read source; valid bytecode/startup-image
and native artifact startup may not. The focused checker records `source.parse`
for source VM execution, then deletes the source and successfully runs the
resulting `.vjbc` through both `vj run` and `vj-server`, plus the native
executable; artifact traces contain no source/compiler phases. This closes only
the source-read definition and evidence slice. Compiler-process, mutable-cache,
invalidation, and complete per-mode trace gates remain open.

#### P0-01 compiler-process boundary checkpoint — 2026-08-31

The execution-mode contract defines `vj compiler-service <entry.vj>` as the
only explicit separate VJ compiler process. `vj run <entry.vj>` and
`vj build` compile in the invoking `vj` process; artifact `vj run`, direct
native startup, and `vj-server` do not invoke a compiler process. The focused
checker started the service through its real Unix socket, observed its process
identity with `ps`, and shut it down through the protocol. The same run proved
VM source execution and artifact/native execution remain semantically equal
and that artifact traces contain no compiler phases. Mutable-cache,
invalidation, and complete per-mode trace gates remain open.

#### P0-01 mutable-cache boundary checkpoint — 2026-08-31

The execution-mode contract now separates mutable development cache ownership
from user-selected artifact output. Cached source `vj run` may write the run
cache; cached `vj build`/native preparation may write the build cache; and the
explicit `vj compiler-service` may publish its run/module cache. `--no-cache`
builds do not create the configured build-cache root. Bytecode/native artifact
startup through `vj run`, direct native startup, and `vj-server` remain
read-only even when both cache directories are explicitly writable paths.
The focused checker observed `.vjbc` plus manifest output for source `run`, a
native object under `VJ_CACHE`, no `--no-cache` cache root, and no cache writes
in all three artifact-start paths. Invalidation and the complete per-mode
trace gate remain open.

#### P0-01 invalidation boundary checkpoint — 2026-08-31

The contract now requires owning-boundary invalidation with no fallback:
run-cache source/compiler/dependency identity mismatch recompiles from source;
bytecode and startup-image schema, ABI, target, size, and checksum mismatch
reject; native cache fingerprints change with source/compiler/native inputs;
and incompatible native target or staged dependency identity is rejected by
the release startup gate. The focused checker observed cache-ABI invalidation,
source/dependency invalidation with changed VM output `12/4`, native rebuild
with changed output `12/4`, corrupt bytecode rejection, valid startup-image
execution, and corrupt startup-image rejection. The CLI fixture and complete
per-mode trace gate remain open.

#### P0-01 CLI fixture checkpoint — 2026-08-31

The executable fixture `scripts/checks/runtime/check_vj_runtime_execution_modes.py`
now covers source `run`, startup-image preparation, bytecode/native `build`,
direct native and `vj-server` startup, the explicit compiler service, the
native AOT lane, unsupported top-level mode spellings, and incomplete
prepared-image selection. It checks VM/native output and startup traces, not
exit status alone. The focused run passed; only the complete per-mode trace
evidence gate remains open for P0-01.

#### P0-01 complete process-trace checkpoint — 2026-08-31

The mode checker now validates the JSONL phase schema for source `run`,
bytecode artifact `run`, startup-image start, `vj-server`, and direct native
startup. Source traces expose parse, semantic, IR/bytecode, VM create/load and
execution; artifact traces expose artifact load, VM create/module load/
initialization and main; native traces expose process/runtime init and end.
The real listener fixture `scripts/checks/stages/check_vj_startup_trace.py`
also passed after the rebuild and proved listener readiness on VM/native
paths. The server host now closes `StartupTraceState`, so every traced server
process emits `startup.end`. This closes P0-01.

### VJ-RUNTIME-SUPERSET-P0-02 — Freeze Node capability parity scope

- [x] Inventory the Node-class baseline: HTTP/1.1, keep-alive, headers,
  body limits, chunked responses, streaming, aborts, timeouts, routing,
  middleware, error middleware, cookies, TLS boundary, WebSocket boundary,
  async/await, worker offload, process signals, logging, profiling, testing,
  package dependencies, and deployment.
- [x] Classify each item as language, stdlib, runtime, framework, toolchain,
  package, or deployment responsibility.
- [x] Mark explicit non-goals rather than leaving silent incompatibilities.
- [x] Add one executable acceptance row for every required capability.
- [x] Evidence gate: no Node comparison uses an unreviewed feature mismatch.

#### P0-02 Node-class baseline inventory checkpoint — 2026-08-31

[`docs/design/vj-node-class-baseline-inventory-2026-08-31.md`](../../design/vj-node-class-baseline-inventory-2026-08-31.md)
records the Node HTTP/1.1, keep-alive, headers, body limits, chunked/streaming,
abort/timeout, routing, middleware, errors, cookies, TLS, WebSocket,
async/await, worker, signal, logging, profiling, testing, package, and
deployment baseline. Each row is marked `observed`, `partial`, or `open` with
repository evidence; no row converts a narrow VM/native or HTTP smoke result
into a parity claim. The capability classification, executable acceptance
rows, and mismatch-review evidence remain the next P0-02 tasks.

#### P0-02 ownership-classification checkpoint — 2026-08-31

The inventory now assigns every baseline row one primary owner from the
required set: language, stdlib, runtime, framework, toolchain, package, or
deployment. Cross-layer dependencies remain evidence concerns, while task
selection follows the primary owner and does not duplicate work. Executable
acceptance rows and explicit non-goal/mismatch review remain open.

#### P0-02 explicit-boundary checkpoint — 2026-08-31

The inventory now records explicit non-goals for JavaScript/npm drop-in
compatibility, HTTP/2/3 and TLS automation, streaming/backpressure and abort
parity, Node worker/cluster API compatibility, performance guarantees, and
clean-machine package/deployment closure. These boundaries preserve the
current VJ language/runtime ownership model and prevent narrow smoke evidence
from becoming silent incompatibility or performance claims. Executable
acceptance rows and mismatch review remain open.

#### P0-02 acceptance-row registry checkpoint — 2026-08-31

The stable registry
`scripts/checks/runtime/check_vj_node_capability_acceptance_matrix.py` now
contains exactly 22 unique rows, one for every Node-class capability in the
baseline. Each row names its primary owner, positive fixture/command, negative
invariant, VM/native applicability, and `observed`/`partial`/`open` status.
`python3 scripts/checks/runtime/check_vj_node_capability_acceptance_matrix.py
--list` passed and reported 7 explicitly open rows; it does not turn pending
fixtures into passes. Mismatch review and the no-unreviewed-comparison gate
remain open.

#### P0-02 comparison-mismatch checkpoint — 2026-08-31

The comparison contract is now recorded in
[`docs/design/vj-node-comparison-mismatch-review-2026-08-31.md`](../../design/vj-node-comparison-mismatch-review-2026-08-31.md).
The Node and VJ `shape` and `middleware` fixtures are audited as the same
three-request public-handler workload, with exact status and response-body
assertions; the direct `RequestFrame`/`ResponseSink` pair remains a separate
raw-frame lane. The benchmark default now disables the VJ native route-plan
specialization, while an explicit route-plan run receives a distinct runtime
label and comparison-lane field. `python3
scripts/checks/runtime/check_vj_node_comparison_mismatch_review.py --self-test`
passed, including rejection of an in-memory route mutation and an in-memory
route-plan-default mutation. The existing runtime mode checker separately
proves VM/native execution and startup traces. This closes the P0-02 mismatch
review gate without closing the seven open/partial Node capability rows.

### VJ-RUNTIME-SUPERSET-P0-03 — Freeze VJ-exclusive capability scope

- [x] Define startup image semantics and restore order.
- [x] Define native artifact and portable `vjapp` semantics.
- [x] Define GC, allocation-region, pinning, and external-resource boundaries.
- [x] Define task/actor ownership, cancellation, supervision, and recovery.
- [x] Define durable workflow state and snapshot boundaries.
- [x] Define C ABI/C++ runtime embedding and foreign-host boundaries.
- [x] Evidence gate: each exclusive capability has at least one real product
  fixture and one failure/recovery fixture.

#### P0-03 startup-image semantics checkpoint — 2026-08-31

The accepted restore-order contract is
[`docs/design/vj-startup-image-restore-order-contract-2026-08-31.md`](../../design/vj-startup-image-restore-order-contract-2026-08-31.md).
It distinguishes v1 linked-bytecode images from v2 prepared images: v2
validation and bytecode load precede fresh-VM creation and module publication;
ordinary initializers are skipped; selected existing globals are restored;
`__vj_deserialize_main` runs once; only then may shutdown handling, external
resources, listeners, and event-loop service be created. Invalid v2 images fail
before state restore and never fall back to source or v1 interpretation. The
native AOT executable is explicitly a separate lane, not startup-image restore
evidence.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_startup_image_restore_order.py` passed: the
canonical fixture restored `42` with observed order
`module.initialize.skipped` → `startup.state.restore` → `deserialize-main`, a
corrupted image was rejected before restore, missing preparation policy was
rejected, and the native fixture produced `source-main` without crossing the
deserialize boundary. This closes only P0-03's startup-image semantics/order
task; the remaining exclusive capability tasks and aggregate evidence gate stay
open.

#### P0-03 native-artifact/vjapp semantics checkpoint — 2026-08-31

The accepted artifact contract is
[`docs/design/vj-native-artifact-vjapp-contract-2026-08-31.md`](../../design/vj-native-artifact-vjapp-contract-2026-08-31.md).
It distinguishes development cache, relocatable `.vjbc`, target-qualified
native executable, future `.vjapp`, and `.vjimg`; records which owner may read
source or invoke the compiler; and defines target/ABI/dependency/package-root
boundaries. The portable `vjapp` format is specified but intentionally not
shipped: until its launcher/package tasks exist, `--emit vjapp` and `vj start
app.vjapp` fail closed rather than aliasing another artifact.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_native_artifact_vjapp_contract.py` passed. It
proved relocated bytecode execution, source-free native executable startup,
corrupted-bytecode rejection, and the unsupported-vjapp negative boundary.
This closes only the P0-03 native-artifact/vjapp definition task; portable
package implementation, clean-machine install, target matrix, and the P0-03
aggregate exclusive-capability gate remain open.

#### P0-03 GC/resource-boundary checkpoint — 2026-08-31

The accepted boundary contract is
[`docs/design/vj-runtime-gc-resource-boundary-contract-2026-08-31.md`](../../design/vj-runtime-gc-resource-boundary-contract-2026-08-31.md).
It separates VM GC ownership from the native HTTP request allocation scope:
GC objects are borrowed until rooted, pinning is bounded and paired with
`gc_unpin`, and request-local arrays/objects/boxed values are destroyed or
recycled only when they have not escaped. Escaped request values are promoted
before the request storage is released. External files, sockets, processes,
database handles, and tasks retain explicit close/free/wait/shutdown ownership;
GC finalization is leak safety, not the product cleanup protocol. Startup-image
state is relocatable data and cannot carry VM/GC addresses, pins, request
frames, or live external handles.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_gc_resource_boundaries.py` passed. The gate
passed `zig build test-gc`, a GC workload in VM and native lanes, the
file-resource positive/negative fixture in both lanes, and the real native
HTTP request-scope fixture with observed escaped promotion and non-escaping
cleanup. An attempted full `test-native-runtime-strings` aggregate was not
used: its pre-existing async future test remained in `future_get` on this host.
This closes only the GC/allocation/pinning/resource definition task; the
remaining P0-03 task/actor, durable-state, C ABI/foreign-host, and aggregate
evidence gates stay open.

#### P0-03 task/actor-supervision checkpoint — 2026-08-31

The accepted task/actor boundary contract is
[`docs/design/vj-runtime-task-actor-supervision-contract-2026-08-31.md`](../../design/vj-runtime-task-actor-supervision-contract-2026-08-31.md).
It assigns native task records and owner-pump admission to the admitting VM,
keeps future/result observation separate from executor ownership, and gives
mailbox handles an explicit close boundary with the CAF actor hidden behind
the bridge. Cancellation is a single pending-to-cancelled transition;
timeouts are non-terminal observations; executor shutdown cancels queued work
but lets running callbacks finish. There is no implicit parent-child
supervision or transparent retry: recovery observes the terminal failure,
performs caller-owned cleanup/compensation, and explicitly spawns a new task
or recreates a mailbox.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_task_actor_supervision_contract.py` passed the
C++ async suite (`61/61`), task lifecycle/failure/cancellation/timeout/close
VM/native parity, an explicit failure-recovery fixture in both lanes, and the
CAF mailbox ping/pong plus double-close/send-after-close negative fixture in
both lanes. This closes only the P0-03 task/actor ownership definition task;
durable-state, C ABI/foreign-host, and aggregate evidence gates remain open.

#### P0-03 durable workflow-state checkpoint — 2026-08-31

The accepted durable state contract is
[`docs/design/vj-runtime-durable-workflow-state-contract-2026-08-31.md`](../../design/vj-runtime-durable-workflow-state-contract-2026-08-31.md).
It separates instance/checkpoint/runtime snapshot state from timer, event,
task-result, retry, and idempotency input records; binds recovery to the exact
Workflow artifact identity and entry; and prohibits raw pointers, VM/GC
addresses, stacks, callbacks, actors, threads, and live external handles from
crossing the snapshot boundary. Snapshot progression uses monotonic
generations, SQLite write transactions, bounded claims/leases, and completion
only after resumed state is durable; stale claims are retryable and duplicate
live claims are rejected.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_durable_workflow_state_contract.py` passed the
SQLite store, runtime snapshot, idempotency crash/result, durable cancel,
timer-identity, and VM compensation snapshot targets, plus the native
compensation snapshot host. The evidence includes positive save/load/restore
and negative artifact mismatch, invalid/corrupt identity, duplicate/live and
expired claim, cancellation, and duplicate-input paths. This closes only the
P0-03 durable state/snapshot definition task; C ABI/foreign-host and aggregate
evidence gates remain open.

#### P0-03 C ABI/embedding/foreign-host checkpoint — 2026-08-31

The accepted boundary contract is
[`docs/design/vj-runtime-c-abi-embedding-foreign-host-contract-2026-08-31.md`](../../design/vj-runtime-c-abi-embedding-foreign-host-contract-2026-08-31.md).
The runtime, VM, core-ABI, and Workflow host-facing declarations
now use explicit `extern "C"` linkage while their implementations remain
C++20 behind owning interop bridges. The contract fixes move-only runtime/VM
ownership, borrowed component and callback lifetimes, owner-context execution,
bytecode input rules, and fail-closed invalid-handle/invalid-artifact behavior;
it does not claim a universal C source header for C++-only VJ value types.

`VJ_ARTIFACT_ROOT=<current Debug artifact> python3
scripts/checks/runtime/check_vj_c_abi_embedding_foreign_host_contract.py`
passed unmangled runtime/VM/Workflow symbols, the C++20 public-header target,
the VM embedding host's `187/187` positive/negative checks, and the native-tier
runtime host suite. The `ffi.cpp` forward declaration was corrected to consume
the public VM declaration, so the native runtime links the same C ABI bridge.
This closes only the P0-03 C ABI/embedding definition task. The aggregate
evidence gate now runs through
[`scripts/checks/runtime/check_vj_exclusive_capability_evidence.py`](../../../scripts/checks/runtime/check_vj_exclusive_capability_evidence.py)
and its evidence ledger
[`docs/design/vj-runtime-exclusive-capability-evidence-gate-2026-08-31.md`](../../design/vj-runtime-exclusive-capability-evidence-gate-2026-08-31.md).
The aggregate passed all six owning contract gates plus the real VJBlog native
artifact startup path: product listener readiness and compiler-free startup,
VM/native parity where applicable, and explicit failure/recovery checks. This
closes P0-03.

## Program P1 — Make source execution fast by default

### VJ-RUNTIME-SUPERSET-P1-01 — Persistent compiler service

- [x] Keep a compiler daemon alive across repeated `vj run` invocations.
- [x] Reuse parsed grammar state, compiler configuration, stdlib interface
  packs, and target configuration without reinitializing them per process.
- [x] Define daemon ownership, version handshake, idle shutdown, crash recovery,
  and stale-service replacement.
- [x] Reject a daemon whose compiler/runtime ABI or source root does not match.
- [x] Measure daemon startup separately from application startup.
- [x] Evidence gate: ten unchanged repeated launches do not restart the full
  compiler graph and do not rewrite the linked artifact.

#### P1-01 persistent-service lifecycle checkpoint — 2026-08-31

The existing compiler-service implementation owns one parser, semantic
analyzer, module loader, and cache context for the development process. The
real `scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` gate was
rerun against the current Debug artifact: the first VJBlog API + React launch
created the service, the second launch reused the same service PID and linked
artifact and reached backend/frontend readiness, and the gate verified that an
unchanged artifact was not rewritten. Stale service identity replacement and
recovery after an owned service termination also passed. This checkpoint
records daemon-liveness evidence; the P1-01 task is closed by the later
ownership, startup-split, and ten-launch checkpoints.

#### P1-01 compiler-context reuse checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_stage12_2_compiler_service.py` gate
observed one Unix-socket service retaining its parser/semantic/module-loader
context across initial materialization, a leaf refresh, a clean refresh, and
a service restart consuming the valid linked artifact. The current run
measured `initial_ready=0.542s`, `leaf_refresh=0.333s`, `clean_refresh=0.000s`,
and `service_restart=0.197s`; the real VJBlog launcher gate separately proved
the same service PID is reused across application launches. This checkpoint
records parsed/compiler/interface-pack context reuse; the remaining P1-01
closure was handled by the later lifecycle checkpoints.

#### P1-01 service ownership and replacement checkpoint — 2026-08-31

The compiler-service contract now defines launcher ownership of the process and
state records, an identity handshake bound to the service contract version,
the selected `vj` binary, and its LLVM backend, plus deterministic explicit
`quit`/EOF shutdown. It requires stale, dead, unresponsive, and
graph-incompatible services to be replaced before application startup. The
real VJBlog launcher gate passed stale-identity replacement and recovery after
an owned service termination; the Stage12.2 socket gate passed status and
explicit quit. This closes the ownership/version/idle/crash/replacement
definition subtask; the later startup-split and ten-launch checkpoints close
the remaining P1-01 evidence items, while cancellation semantics remain open
for later development-service work.

#### P1-01 compiler-service source-root boundary checkpoint — 2026-08-31

The real `scripts/checks/stages/check_vj_compiler_service_source_root.py`
fixture started the compiler service from one temporary source root, then
requested the same runtime state from a second root. The launcher identified
the live PID as a service from the selected compiler binary, rejected the
entry-point mismatch, terminated the old PID, and started a replacement whose
command line named the second root. The check also stopped the replacement
and verified the process exited. Together with the existing compiler/backend
identity handshake, this closes the ABI/source-root rejection subtask; the
later startup-split and ten-launch checkpoints close the remaining P1-01
evidence items, while cancellation semantics remain open for later work.

#### P1-01 ten-launch evidence checkpoint — 2026-08-31

The real `scripts/checks/stages/check_vj_compiler_service_ten_launches.py`
gate ran ten unchanged VJBlog VM launches after one compiler-service startup.
All ten reached backend/frontend readiness with the same service PID and the
same linked-artifact inode, nanosecond mtime, and size. The first launch was
`3.855/4.193s`; launches 2–10 remained approximately `0.42/0.75s`. The gate
therefore closes the P1-01 ten-launch evidence item; cancellation semantics
remain open for the later development-service work.

#### P1-01 daemon/application startup split checkpoint — 2026-08-31

The real `scripts/checks/stages/check_vj_compiler_service_startup_split.py`
gate measured compiler-service readiness before launching the application,
then measured VM application readiness while reusing the same service PID. It
also measured the native artifact launcher after stopping the service and
asserted that native startup neither emitted the compiler-service marker nor
created compiler-service state. The macOS run observed daemon ready `2.936s`,
VM backend/frontend `3.853/4.193s`, and native backend/frontend `1.262/1.592s`.
This closes the daemon/application startup measurement subtask; the ten-launch
evidence is closed by the adjacent checkpoint, while cancellation semantics
remain open for later development-service work.

### VJ-RUNTIME-SUPERSET-P1-02 — Incremental module graph

- [x] Persist direct import edges and reverse dependency edges.
- [x] Persist source fingerprints and exported-interface fingerprints.
- [x] Rebuild only the dirty closure after a leaf implementation edit.
- [x] Rebuild the dependent closure after a public interface edit.
- [x] Preserve unchanged module artifacts byte-for-byte where eligible.
- [x] Emit hit/miss/rebuild reasons in machine-readable form.
- [x] Evidence gate: leaf edit, exported-type edit, compiler-version edit,
  runtime-ABI edit, target edit, and deleted-module edit all invalidate the
  exact required closure and no larger one.

#### P1-02 source/API fingerprint checkpoint — 2026-08-31

The focused source and exported-API fingerprint gates now resolve the real
repository root and exercise the existing run-cache writer/validator. The
source gate preserves all five module keys across a warm run and changes only
the edited leaf fingerprint. The API gate keeps the fingerprint stable for an
implementation-only edit and changes only the edited leaf after an exported
signature edit; both VM runs remain successful. Native graph execution is
covered by the persisted import-graph gate; the remaining P1-02 work is
API closure widening, artifact preservation, reason reporting, and complete
invalidation coverage.

#### P1-02 exported-API dirty-closure checkpoint — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_api_dirty_closure.py` gate
changed only `apiDirtyLeaf.vj`, detected one exported-API fingerprint change,
and walked the persisted reverse-dependency graph through the affected diamond.
It rebuilt exactly five local modules (`dirty_closure_size=5`,
`rebuilt_modules=5`), retained the two unrelated local module artifacts with
unchanged mtimes and SHA-256 bytes, and reported `reused_modules=56` including
the installed split-pack modules. The edited API leaf changed its bytecode
digest, so the negative stale-artifact assertion also passed. The same edited
graph returned VM `0` and native `0`, with `relink_result=rewritten`. This
closes API closure rebuilding and eligible artifact preservation; machine-

#### P1-02 machine-readable cache-reason checkpoint — 2026-08-31

The owning module planner now emits opt-in JSONL through
`VJ_RUN_CACHE_REASON_FILE` using schema `vj.module-cache-reason.v1`. Each local
module record separates `cache_result` (`hit`/`miss`) from `action`
(`reuse`/`rebuild`) and records one of the source, exported-API,
reverse-dependent-API, valid-artifact, or missing/invalid-artifact reasons.
The API-closure fixture parsed exactly seven schema-valid records: the edited
leaf was `exported-api-changed`, all four reverse dependents were
`reverse-dependent-api-change`, and both unrelated modules were `hit`/`reuse`
with `valid-artifact`. VM/native execution remained `0`/`0`.

#### P1-02 complete invalidation-matrix checkpoint — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_invalidation_matrix.py` gate
passed after running the leaf, exported-API, and compiler-identity gates. A
compiler-content change rebuilt exactly the five local modules; a changed
runtime-core input likewise rebuilt exactly five local modules without a
partial closure. Native target selection produced distinct cached objects for
`host` and `macos-x64`. Removing the imported leaf failed closed with a
non-zero owning module-read diagnostic and no partial stale rebuild. The
fixture retained VM success and native success evidence from the focused leaf
and API gates. This closes the P1-02 invalidation evidence gate.

#### P1-02 leaf dirty-closure checkpoint — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_leaf_dirty_closure.py` gate
now resolves the repository root and the current split-cache layout. A leaf
implementation edit rebuilt exactly one local module (`rebuilt=1`), reused the
other four local module artifacts unchanged, retained a valid linked artifact,
and ran successfully in VM and native lanes. This closes only the leaf
dirty-closure item; API closure widening, byte-for-byte preservation,
machine-readable reasons, and complete invalidation remain open.

#### P1-02 persisted import-graph checkpoint — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_import_edges.py` fixture ran
through the existing module-loader and run-cache writers. Its manifest
contained the exact five canonical direct edges and five reverse-dependency
edges for the diamond graph; the negative assertion rejected an invalid
transitive entry-to-leaf edge. The same source graph returned VM `0` and native
`0`. This closes only the direct/reverse edge persistence item; fingerprints,
closure rebuilding, artifact preservation, reason reporting, and the complete
invalidation gate remain open.

### VJ-RUNTIME-SUPERSET-P1-03 — Prepared bytecode artifact

- [x] Define a relocatable bytecode container separate from mutable development
  cache directories.
- [x] Include module table, entry point, dependency closure, ABI, target,
  compiler identity, stdlib identity, and source/dependency fingerprints.
- [x] Allow `vj run app.vjbc` to run without source parsing or graph compilation.
- [x] Verify artifact integrity before VM initialization.
- [x] Reject incompatible artifacts with actionable diagnostics.
- [x] Evidence gate: copy the artifact to a different directory and run it
  without the source tree, then corrupt each manifest field and verify safe
  rejection.

#### P1-03 standalone bytecode-container checkpoint — 2026-08-31

The accepted bytecode artifact contract treats `.vjbc` as a user-facing linked
VM bundle, separate from the mutable `.vj-run-cache` implementation directory.
`scripts/checks/stages/check_stage12_2_bytecode_artifact.py` now asserts that a
`vj build --emit bytecode --no-cache` publication and subsequent direct
`vj run <artifact.vjbc>` create no development-cache files. The clean cwd/HOME
run also proves the artifact is loaded directly without source parsing or
module-graph compilation. This closes only the P1-03 container/cache-separation
definition; metadata completeness, relocation, integrity-field coverage, and
the aggregate P1-03 gate remain open.

#### P1-03 container identity checkpoint — 2026-08-31

The linked `.vjbc` serializer now embeds a self-describing
`vj.application-artifact.v1` identity table instead of relying on the mutable
development cache. The table records the bytecode/runtime ABI, target,
compiler fingerprint, entry path and function, complete ordered module table,
dependency closure, per-module source fingerprints, a closure fingerprint, and
stdlib identity. The focused artifact gate observed all fields on the five-
module diamond graph, ran that artifact from a clean cwd/HOME without source
or graph compilation, and rejected an incompatible serialized version before
VM execution. The independent execution-mode gate retained VM and native
artifact source-free startup evidence. This closes only the P1-03 metadata
inclusion item; relocation, integrity-field coverage, and the aggregate P1-03
gate remain open.

#### P1-03 pre-VM integrity checkpoint — 2026-08-31

`bc_deserialize_with_backing` now remains the authoritative validation boundary
for linked bytecode: magic/version, serialized size, and CRC are checked before
module publication or VM creation. The focused artifact gate exercises both a
version mismatch with a valid recomputed checksum and a checksum-corrupt
payload; each fails non-zero, and its independent startup trace contains no
`vm.create` or `vm.load.module` event. The CLI trace path was corrected to stop
adding synthetic VM phases after a failed artifact load. This closes only the
P1-03 pre-VM integrity item; actionable diagnostics, per-field corruption
coverage, and the aggregate P1-03 gate remain open.

#### P1-03 actionable rejection diagnostics checkpoint — 2026-08-31

The bytecode loader now preserves a calling-thread-local failure reason across
the real artifact boundary. Incompatible version failures report the observed
and expected bytecode versions; checksum failures report stored and computed
values; truncation, size, magic, allocation, and malformed-section failures
have explicit diagnostics as well. The focused artifact gate asserts the
version and checksum messages and their non-zero status, while the independent
execution-mode gate retains VM/native artifact startup evidence. This closes
only the P1-03 actionable-diagnostics item; per-field corruption coverage and
the aggregate P1-03 gate remain open.

#### P1-03 direct artifact execution checkpoint — 2026-08-31

The direct artifact path is now covered by the clean artifact gate: a linked
`.vjbc` copied to an isolated working directory runs through `vj run` with its
source tree unavailable, emits the expected VM result, and records no source
parse, semantic analysis, IR, bytecode, or module-graph compilation phase. The
same gate rejects an incompatible serialized version before VM execution, and
the runtime mode fixture separately retains source-free native startup
evidence. This closes only the P1-03 direct `vj run app.vjbc` execution item;
integrity-field coverage and the aggregate P1-03 gate remain open.

#### P1-03 relocation and manifest-corruption evidence checkpoint — 2026-08-31

The final evidence gate passed on the five-module diamond artifact. The test
copied the linked bundle into a separate directory, removed the temporary
source tree, and ran it from the clean cwd/HOME with the expected VM result.
It then corrupted every manifest field class and every module/dependency record
(17 independent payloads); all were rejected with checksum diagnostics before
`vm.create` or `vm.load.module`. Together with the preceding metadata,
pre-VM-integrity, and actionable-diagnostic checkpoints, this closes P1-03.

### VJ-RUNTIME-SUPERSET-P1-04 — Fast default `vj run`

- [x] Make valid module/bytecode cache reuse the default path rather than an
  opt-in diagnostic mode.
- [x] Keep first-run compilation visible and measurable.
- [x] Keep unchanged second-run startup free of source-main, semantic analysis,
  IR generation, bytecode generation, and dependency recompile events.
- [x] Make partial edits incrementally rebuild rather than silently falling
  back to whole-program compilation.
- [x] Evidence gate: cold source, warm source, leaf edit, public-interface edit,
  and invalid cache runs produce a five-row startup report.

#### P1-04 default cache-reuse checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_stage12_2_default_cache_reuse.py`
gate ran a five-module diamond through ordinary `vj run` with no
`VJ_RUN_CACHE` setting. The cold run compiled from source and published the
entry manifest; the unchanged warm run hit the valid cache and its startup
trace contained no source parse, semantic analysis, IR, bytecode, module-pack,
or relink phase. The explicit `VJ_RUN_CACHE=0` run supplied the negative
control and returned to source compilation. The same fixture completed in VM
and native lanes. This closes only P1-04's default cache-reuse item; first-run
measurement, five-row startup reporting, and invalidation behavior remain open.

#### P1-04 cold compilation measurement checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_stage12_2_default_cache_reuse.py`
gate now requires the cold default run to expose source parsing, semantic
analysis, and total-runtime timings in CLI output, plus numeric durations for
source/semantic and VM execution phases in the JSONL startup trace. The same
run completed the fixture successfully and retained the warm-cache and
cache-disabled controls. This closes only P1-04's first-run visibility and
measurement item; unchanged warm exclusion, edit closure, and the five-row
startup report remain open.

#### P1-04 warm cache compiler-exclusion checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_stage12_2_default_cache_reuse.py`
gate now requires the unchanged second `vj run` to report a cache hit and to
exclude source parsing, semantic analysis, IR/bytecode generation, module-pack
materialization, relinking, compiler workers, dependency levels, and module
rebuild output. Its trace must contain cache load and VM execution phases, and
the explicit cache-disabled control still proves source execution remains
available. This closes only P1-04's warm compiler-exclusion item; edit closure
and the five-row startup report remain open.

#### P1-04 partial-edit incremental rebuild checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_stage12_2_incremental_run_stats.py`
gate edits only the leaf implementation in the five-module diamond. The next
VM run reports `dirty_closure_size=1`, `rebuilt_modules=1`,
`reused_modules=4`, and `relink_result=rewritten`; explicit negative checks
reject Phase 3/4 whole-entry code generation. The edited fixture also builds
and runs successfully in the native lane. This closes only P1-04's
partial-edit incremental-rebuild item; public-interface, invalid-cache, and
aggregate startup-report rows remain open.

#### P1-04 five-row startup report checkpoint — 2026-08-31

The aggregate `scripts/checks/stages/check_stage12_2_startup_report.py` gate
emitted five passing JSONL rows for cold source, warm source, leaf edit,
public-interface edit, and invalid cache. Cold execution exposed source,
semantic, bytecode, and VM phases with numeric startup timings; warm execution
used the cache with compiler phases absent; the leaf and public-interface rows
reported `1/1/4` and `5/5/2` dirty/rebuilt/reused module counts respectively;
the invalid-cache row corrupted the linked artifact, observed its checksum
rejection before VM execution, then recovered through source compilation. The
leaf row also passed native build/run parity. The linked cache validator now
deserializes the artifact before accepting cache reuse, so this closes P1-04.

## Program P2 — Startup image and application packaging

### VJ-RUNTIME-SUPERSET-P2-01 — Relocatable startup-image format

- [x] Separate compile cache, bytecode container, native artifact, and startup
  image in both documentation and file format.
- [x] Define image header, version, endian/word-size, target triple, runtime
  ABI, stdlib ABI, capability mask, module fingerprints, and checksum.
- [x] Define relocatable references and prohibit raw process pointers,
  file descriptors, sockets, mutexes, thread IDs, and request state.
- [x] Define lazy function materialization and lazy dependency restoration.
- [x] Define image size budget and memory-map policy.
- [x] Evidence gate: serialize, relocate, restore, and run the same image in a
  clean process with no source parse or dependency compilation.

#### P2-01 artifact-class separation checkpoint — 2026-08-31

The accepted boundary is recorded in
[`docs/design/vj-runtime-artifact-class-contract-2026-08-31.md`](../../design/vj-runtime-artifact-class-contract-2026-08-31.md).
Run-cache manifests now carry mandatory `artifact\tdevelopment-cache` identity
under cache ABI 23; portable bytecode and startup images retain distinct
little-endian `VJBC`/`VJIM` container identities, and native output is checked
as a target executable format. The focused
`scripts/checks/stages/check_stage12_2_artifact_class_boundary.py` gate passed
source-cache publication, relocated bytecode VM execution, startup-image VM
execution, source-free native execution, and wrong-cache-class rejection with
an owning diagnostic. The remaining P2-01 header, relocation, lazy-restore,
size-policy, and clean-process image gates remain open.

#### P2-01 linked-image header checkpoint — 2026-08-31

The v3 header contract is recorded in
[`docs/design/vj-runtime-startup-image-header-contract-2026-08-31.md`](../../design/vj-runtime-startup-image-header-contract-2026-08-31.md).
The linked `.vjimg` writer now emits a fixed 104-byte little-endian header
with version, host word-size, target triple, runtime ABI, stdlib ABI,
capability mask, non-zero module count, payload fingerprint, payload size,
and independent header/payload checksums. The parser rejects mismatched
identity, fingerprint, size, and checksum fields before VM creation; prepared
v2 images retain their separate bytecode/state format. The focused
`scripts/checks/stages/check_vj_startup_image_header_fields.py` gate passed
valid clean-process VM restore and nine negative field/checksum mutations.
The remaining relocation-reference, lazy-restore, size-policy, and aggregate
clean-process gates remain open.

#### P2-01 relocatable-state checkpoint — 2026-08-31

The relocatable-reference contract is recorded in
[`docs/design/vj-runtime-relocatable-reference-contract-2026-08-31.md`](../../design/vj-runtime-relocatable-reference-contract-2026-08-31.md).
Prepared state now has a primitive-only wire format: null, booleans, inline
integers, doubles, and UTF-8 strings are encoded as values, while heap
aggregates, closures/functions, boxed integers, VM/GC addresses, and live
external resources cannot cross the image boundary. Canonical
`<module-path>::<global>` selections are resolved against published module
bindings; unmatched selections and empty selected state reject before image
publication. The focused
`scripts/checks/stages/check_vj_startup_state_relocation_boundary.py` gate
passed primitive restore and array/object/function rejection cases; the
restore-order, header-field, and P1 startup-report gates also passed. This
closes the P2-01 relocatable-reference definition cell; lazy restoration,
size policy, and aggregate clean-process image evidence remain open.

#### P2-01 lazy function/dependency restoration checkpoint — 2026-08-31

The lazy startup contract is recorded in
[`docs/design/vj-runtime-lazy-startup-materialization-contract-2026-08-31.md`](../../design/vj-runtime-lazy-startup-materialization-contract-2026-08-31.md).
The loader no longer treats a qualified module path as sufficient evidence that
a function is part of the executable interface: linked private definitions are
qualified too, so publication now follows exported flags, explicit initializer
indices, and actual global-value references. Private dependency helpers remain
unmaterialized after image load and are created through the owning module cache
only when `__vj_deserialize_main` reaches them. The focused
`scripts/checks/stages/check_vj_startup_lazy_dependency.py` gate passed a real
two-module prepared-image restore, native semantic control, and corrupt-image
rejection; the existing header, relocation, restore-order, and five-row startup
report gates also passed. This closes the P2-01 lazy restoration definition cell;
image size policy and aggregate clean-process image evidence remain open.

#### P2-01 image-size and memory-map checkpoint — 2026-08-31

The size and mapping contract is recorded in
[`docs/design/vj-runtime-startup-image-size-policy-2026-08-31.md`](../../design/vj-runtime-startup-image-size-policy-2026-08-31.md).
The 512 MiB limit now applies to the complete v2/v3 image, including its
format header; writers reject oversized bytecode-plus-state before opening the
output, and readers reject oversized files before vector allocation or
`mmap`. Unix linked images use read-only private mappings retained only by the
deserialized module, while prepared state remains a bounded copy path. The
focused `scripts/checks/stages/check_vj_startup_image_size_policy.py` gate
passed linked VM, prepared restore, native control, and sparse oversized-image
rejection; all header, relocation, lazy, restore-order, and P1 aggregate
regressions passed. This closes the P2-01 size-policy definition cell; the
aggregate clean-process source/image equivalence gate remains open.

#### P2-01 aggregate clean-process image checkpoint — 2026-08-31

The focused `scripts/checks/stages/check_vj_startup_image_clean_process.py`
gate built linked and prepared images in one process, copied both artifacts to
a separate clean launch directory, and restored them in fresh processes with
no source or dependency files in the launch directory. Linked VM startup,
prepared state restore through `__vj_deserialize_main`, and the native source
control all produced the expected results; traces contained VM load phases but
no source parse, semantic, IR, bytecode, or module-cache compilation phases.
The size, header, relocation, lazy, restore-order, and P1 aggregate gates also
passed. This closes the P2-01 aggregate image evidence gate and the full P2-01
task.

### VJ-RUNTIME-SUPERSET-P2-02 — Deserialize-main and resource rehydration

- [x] Add a dedicated restore entry point before application `main`.
- [x] Recreate event-loop owners, worker pools, DB pools, sockets, and other
  process-local resources after image restore.
- [x] Make restore order explicit: runtime → module state → application state
  → external resources → listener → main/request service.
- [x] Reject images containing non-serializable live resources.
- [x] Evidence gate: restore with missing DB, changed environment, unavailable
  port, and interrupted initialization; verify deterministic failure and no
  leaked resources.

#### P2-02 dedicated deserialize-main entry checkpoint — 2026-08-31

The startup-image contract requires `__vj_deserialize_main` as the single
process-local handoff after VM creation, module loading, initializer skip, and
state restoration; ordinary source/native `main` remains a separate control
path. `scripts/checks/stages/check_vj_startup_deserialize_entry.py` passed a
prepared VM restore that produced `42` without `source-main`, rejected a
prepared image whose source had no deserialize hook, and ran that source
through a native executable as the semantic control. This closes only the
P2-02 dedicated-entry definition/evidence cell; resource rehydration, order
coverage, live-resource rejection, and failure-injection gates remain open.

#### P2-02 task/event-loop owner rehydration slice — 2026-08-31

The prepared-image runner creates a fresh VM owner after image validation, and
`__vj_deserialize_main` is the first place allowed to create process-local
task/event-loop work. `scripts/checks/stages/check_vj_startup_resource_rehydration.py`
passed a prepared image whose deserialize hook created and waited for a worker
task, then passed the native source control without entering the restore-only
hook. The task/event-loop and DB/socket slices cover fresh VM ownership,
worker execution, DB pool acquisition/release, and listener bind/close. This
closes the P2-02 process-resource rehydration definition/evidence cell;
explicit restore order, live-resource rejection, and failure-injection gates
remain open.

#### P2-02 DB/socket rehydration slice — 2026-08-31

The same restore-only ownership boundary was exercised for external resources:
`__vj_deserialize_main` created an in-memory SQLite connection and an ephemeral
loopback listener, performed real schema/bind checks, and explicitly closed
both before startup completed. `scripts/checks/stages/check_vj_startup_db_socket_rehydration.py`
passed the prepared VM path and verified that the native source control did
not enter the restore-only hook. Together with the task/event-loop slice this
covers the worker, event-loop, database-pool, and socket cases. Explicit
restore order, live-resource rejection, and failure-injection gates remain
open.

#### P2-02 explicit restore-order checkpoint — 2026-08-31

The restore-order contract is recorded in
[`docs/design/vj-runtime-startup-restore-order-contract-2026-08-31.md`](../../design/vj-runtime-startup-restore-order-contract-2026-08-31.md).
Prepared startup now exposes ordered runtime, module, application-state,
external-resource, listener, and service trace boundaries; the deserialize
hook is the external-resource boundary and ordinary `main` is excluded from
the prepared path. `scripts/checks/stages/check_vj_startup_restore_order.py`
passed the complete order, missing-hook rejection, and native source control.
This closes only the P2-02 restore-order cell; live-resource rejection and
failure-injection gates remain open.

#### P2-02 live-resource rejection checkpoint — 2026-08-31

The relocatable-state boundary now consults the owning native resource tables
before encoding integer-valued handles; active DB connections/results/pools/
statements, sockets, and task handles are rejected as process-local values
instead of being serialized as primitives. The focused
`scripts/checks/stages/check_vj_startup_live_resource_rejection.py` gate passed
safe primitive restore, rejected a prepared image whose `__vj_prepare` held an
active DB pool, and kept the native source control on ordinary `main`. This
closes the P2-02 live-resource rejection cell; the failure-injection gate
remains open.

#### P2-02 restore failure-injection checkpoint — 2026-08-31

The startup failure contract is recorded in
[`docs/design/vj-runtime-startup-failure-injection-contract-2026-08-31.md`](../../design/vj-runtime-startup-failure-injection-contract-2026-08-31.md).
The focused `scripts/checks/stages/check_vj_startup_failure_injection.py` gate
passed a prepared VM image through missing-DB, changed-environment,
unavailable-port, and interrupted-initialization cases. The three failure
cases returned non-zero twice with the same runner-owned diagnostic and
stopped before external-end/listener/service handoff; the interrupted
listener port was rebound after each failed child, proving no OS-level socket
leak. The changed-environment case restored successfully from the current
process environment, and the native control stayed on ordinary `main`. This
closes the P2-02 failure-injection evidence gate and the full P2-02 task.

### VJ-RUNTIME-SUPERSET-P2-03 — One-command application launcher

- [x] Make `vj start app.vjapp` independent of the development compiler.
- [x] Make `vj run app.vj` automatically select cache, prepared artifact, or
  source compilation according to explicit validity rules.
- [x] Let `vj blog` own artifact selection, migration policy, API/frontend
  process ownership, port reporting, signal forwarding, and cleanup.
- [x] Keep development and production modes explicit; do not silently compile
  in a production start path.
- [x] Evidence gate: clean machine install → one command → listener ready →
  first real request → graceful shutdown.

#### P2-03-01 portable `.vjapp` launcher checkpoint — 2026-08-31

The launcher contract is recorded in
[`docs/design/vj-runtime-vjapp-launcher-contract-2026-08-31.md`](../../design/vj-runtime-vjapp-launcher-contract-2026-08-31.md).
`vj start app.vjapp` now validates the schema-1 manifest, runtime version,
relative `.vjbc` entry, and SHA-256 digest before handing the entry to the
adjacent compiler-free `vj-server` host. The focused
`scripts/checks/stages/check_vj_vjapp_launcher.py` gate passed a source-free
portable bundle, confirmed no compiler phases in the startup trace, rejected
tampered, traversal, and wrong-kind manifests, and passed the native build/run
control. This closes only P2-03-01; cache selection, VJBlog ownership,
explicit production policy, and the clean-machine request/shutdown gate remain
open.

#### P2-03-02 automatic run-artifact selection checkpoint — 2026-08-31

The selection contract is recorded in
[`docs/design/vj-runtime-run-artifact-selection-contract-2026-08-31.md`](../../design/vj-runtime-run-artifact-selection-contract-2026-08-31.md).
`vj run app.vj` now accepts a same-stem prepared image only when its strict
manifest matches the canonical source/image paths, runtime version, current
source SHA-256, and authenticated prepared-image payload. A valid prepared
image is selected before the existing run cache; an invalid or stale image
falls through to a valid cache and then source compilation, while the explicit
`vj start` production path remains fail-closed. The focused
`scripts/checks/stages/check_vj_run_artifact_selection.py` gate passed prepared
restore without source parsing, source-fingerprint invalidation, cache hit,
malformed-manifest rejection, and the native source control. This closes
P2-03-02; VJBlog ownership, explicit production policy, and the clean-machine
request/shutdown gate remain open.

#### P2-03-03 VJBlog launcher ownership checkpoint — 2026-08-31

The launcher ownership contract is recorded in
[`docs/design/vj-runtime-vjblog-launcher-ownership-contract-2026-08-31.md`](../../design/vj-runtime-vjblog-launcher-ownership-contract-2026-08-31.md).
`run_local_full.sh` now coordinates the development VM/compiler-service path
and the production-like native API/migration path, reports the selected API
and frontend ports, performs the documented schema-status-78 migration once,
and owns API/frontend child shutdown. The VM gate
`scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` passed real API
and React readiness, migration, artifact/service reuse, stale identity
replacement, killed-service recovery, launcher-only SIGTERM, clean exit, and
both port-release checks. The native gate
`scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh` passed
compiler-free native migration/API startup, `/health`, and graceful SIGTERM
shutdown. This closes P2-03-03; explicit production-mode policy and the
clean-machine request/shutdown gate remain open.

#### P2-03-04 explicit development/production mode checkpoint — 2026-08-31

The runtime-mode contract is recorded in
[`docs/design/vj-runtime-vjblog-runtime-mode-contract-2026-08-31.md`](../../design/vj-runtime-vjblog-runtime-mode-contract-2026-08-31.md).
Production VJBlog startup now rejects the development-only API launcher and
explicit VM mode, and `auto` fails before artifact discovery when the native
API, migration, or manifest artifact is missing; it cannot silently fall back
to VM/compiler startup. The focused
`scripts/checks/product/vjblog/check_vjblog_runtime_mode_policy.py` gate passed
all three negative boundaries. With `VJ_ENV=production` and `auto`, the native
artifact startup gate passed compiler-free migration, `/health`, and graceful
SIGTERM; the VM fast-launcher gate passed after the guard as a development
control. This closes P2-03-04; the clean-machine request/shutdown evidence
gate remains open.

#### P2-03 clean staged-package launcher evidence checkpoint — 2026-08-31

The clean-launcher gate passed from a temporary staged VJBlog package root
with its package-local `vj-express` dependency and isolated runtime root.
`scripts/checks/product/vjblog/check_vjblog_clean_launcher.py` started the
one-command API launcher, observed the one-time migration, reached the API
listener, completed a real `/api/posts` request, sent launcher-owned SIGTERM,
and verified clean exit, API-port release, and compiler-service cleanup. The
existing VM+React ownership gate and production native artifact gate passed as
the corresponding application-path controls. This closes the P2-03 evidence
gate and full P2-03.

### VJ-RUNTIME-SUPERSET-P2-04 — Published package closure

- [x] Publish complete `vj-express` source, metadata, stdlib dependencies, and
  package identity required by the application closure.
- [x] Add a clean npm install test that does not reuse the repository's source
  tree or hidden local module packs.
- [x] Verify package path, import path, case, manifest, lockfile, and target
  relocation behavior.
- [x] Ensure the package cannot accidentally fall back to a different local
  `stdlib/express` copy.
- [x] Evidence gate: clean-machine VJBlog package build/start/migrate/API test
  passes without a separately supplied VJ compiler artifact unless the chosen
  package contract explicitly includes that runtime.

#### P2-04-01 published package closure checkpoint — 2026-08-31

The published-package contract is recorded in
[`docs/design/vj-express-published-package-contract-2026-08-31.md`](../../design/vj-express-published-package-contract-2026-08-31.md).
`vj-express` now publishes its complete VJ source surface, README, dual
manifests, exact release identity, and explicit source-only package boundary;
VJBlog's npm and VJ manifests depend on that exact release line. The focused
`scripts/checks/product/express/check_express_published_package.py` gate packed
both packages, checked the archive inventory and identity, rejected a tampered
package identity, then extracted the archives into a relocated package-local
tree and passed VM migration/API plus native O2 migration/API. The imported
function compiler root cause found during this gate was fixed by restoring the
complete defer-entry stack instead of resizing it with default entries. This
closes P2-04-01 only; clean npm installation, relocation matrix, fallback
exclusion, and clean-machine startup remain open.

#### P2-04-02 clean npm install checkpoint — 2026-08-31

The clean-install contract is recorded in
[`docs/design/vj-express-clean-npm-install-contract-2026-08-31.md`](../../design/vj-express-clean-npm-install-contract-2026-08-31.md).
The focused `scripts/checks/product/express/check_express_clean_npm_install.py`
gate consumed only a real `npm pack` archive, installed it offline into a
repository-external consumer with isolated npm configuration/cache and no VJ
environment inputs, and verified the generated lockfile, real package
directory, exact archive file set, no symlinks, and no repository paths. Its
negative control installed a copied archive with a tampered version and
rejected it at the package-identity gate. This closes P2-04-02 only; path,
import, case, manifest, lockfile, target relocation, fallback exclusion, and
clean-machine startup remain open.

#### P2-04-03 package relocation matrix checkpoint — 2026-08-31

The relocation contract is recorded in
[`docs/design/vj-express-relocation-matrix-contract-2026-08-31.md`](../../design/vj-express-relocation-matrix-contract-2026-08-31.md).
The focused `scripts/checks/product/express/check_express_relocation_matrix.py`
gate installed the real archive into nested, dotted, and space-containing
repository-external paths, verified manifest/lockfile/archive identity, and
passed bare-package and `vj-express/request` imports through both VM execution
and native O2 build/run. Its wrong-case import negative exposed the
case-insensitive macOS filesystem boundary; the package resolver now checks
each resolved filesystem component for exact spelling before accepting a
source file. This closes P2-04-03 only; fallback exclusion and clean-machine
startup remain open.

#### P2-04-04 no-local-fallback checkpoint — 2026-08-31

The no-fallback contract is recorded in
[`docs/design/vj-express-no-local-fallback-contract-2026-08-31.md`](../../design/vj-express-no-local-fallback-contract-2026-08-31.md).
The focused `scripts/checks/product/express/check_express_no_local_fallback.py`
gate installed the real package, added a same-name decoy under a local
`stdlib/express`, and passed the installed bare package through VM and native
O2 execution. A missing installed-package subpath failed in both paths rather
than resolving the decoy. The package resolver now treats an existing
ancestor `node_modules` package directory as the owning closure and fails
closed when that closure lacks the requested entry. This closes P2-04-04 only;
the clean-machine startup gate remains open.

#### P2-04-05 clean-machine package gate — 2026-08-31

The resolved package contract is recorded in
[`docs/design/vjblog-clean-machine-package-blocker-2026-08-31.md`](../../design/vjblog-clean-machine-package-blocker-2026-08-31.md).
The target-specific VJBlog npm package now stages a complete relocatable VJ
runtime under `runtime/`; `build:api` selects that package-local compiler when
no external `VJ_BIN` or `VJ_ARTIFACT_ROOT` is present. The focused gate packed
the staged application plus the real `vj-express` archive, installed them
offline outside the repository, removed every external `VJ_*` input, and
passed the missing-runtime negative, package-local VM API smoke, API/migration
native builds, clean SQLite migration, `npm start`, `/health`, `/api/posts`,
and clean shutdown. This
closes P2-04-05 and the P2-04 published package gate.

## Program P3 — Rust-inspired safe and optimizable source model

### VJ-RUNTIME-SUPERSET-P3-01 — `Option` and `Result`

- [x] Define canonical `Option<T>` and `Result<T,E>` representation.
- [x] Define construction, matching, propagation, serialization, FFI, and
  async behavior.
- [x] Add compiler diagnostics for ignored `Result` values where policy requires.
- [x] Migrate filesystem, network, database, process, and package boundaries
  incrementally without compatibility aliases.
- [x] Evidence gate: success, absent value, retryable error, fatal error,
  cancellation, and native/VM parity fixtures.

#### P3-01 canonical representation checkpoint — 2026-08-31

The representation slice is closed by
[`vj-runtime-option-result-contract-2026-08-31.md`](../../design/vj-runtime-option-result-contract-2026-08-31.md).
`stdlib/std/result.vj` now owns the canonical generic enum declarations:
`Option<T> { None, Some(T) }` and `Result<T,E> { Ok(T), Err(E) }`. The existing
enum discriminant, applied-generic type, constructor, and pattern-matching
paths remain the single implementation path. The VM fixture constructs and
matches all four variants; the native pipeline runs the same fixture; and the
negative fixture rejects a string payload for `Result<int,string>::Ok` during
semantic analysis. Construction/matching policy, propagation, serialization,
FFI, async behavior, ignored-result diagnostics, and boundary migration remain
open under this P3-01 task.

#### P3-01 construction and matching checkpoint — 2026-08-31

The construction/matching contract is recorded in
[`vj-runtime-option-result-construction-match-contract-2026-08-31.md`](../../design/vj-runtime-option-result-construction-match-contract-2026-08-31.md).
Canonical constructors continue through the ordinary enum constructor path,
while match arms now validate variant ownership, unit/tuple payload arity,
nested variant payloads, and literal payload assignability against the
concrete subject type before binding arm variables. The valid `std.result`
fixture passed in the VM and in the complete native pipeline; the invalid
`Option<int>::Some("not-an-int")` pattern failed during semantic analysis and
produced no object artifact. Propagation, serialization, FFI, async behavior,
ignored-result diagnostics, and boundary migration remain open.

#### P3-01 serialization checkpoint — 2026-08-31

The serialization contract is recorded in
[`vj-runtime-option-result-serialization-contract-2026-08-31.md`](../../design/vj-runtime-option-result-serialization-contract-2026-08-31.md).
The VM and native JSON paths now serialize canonical enum variants as a stable
tagged object: unit variants emit `{"tag":"Name"}`, while payload variants
emit `{"tag":"Name","payload":...}`. The runtime preserves the enum type
identity through bytecode and LLVM variant construction, resolves linked
introspection metadata for native enum descriptors, and rejects unknown
discriminants or unsupported nested payloads instead of emitting misleading
JSON. The positive fixture covered `Option::None`, `Option::Some(7)`,
`Result::Ok(7)`, and `Result::Err("retry")`; the negative callable-payload
fixture failed closed in both VM and native pipeline. Propagation, FFI, async
behavior, ignored-result diagnostics, and boundary migration remain open.

#### P3-01 FFI checkpoint — 2026-08-31

The FFI contract is recorded in
[`vj-runtime-option-result-ffi-contract-2026-08-31.md`](../../design/vj-runtime-option-result-ffi-contract-2026-08-31.md).
`FFI_TYPE_VJ_VALUE` and the single canonical signature spelling `vj_value`
transport exactly one borrowed `VjValue` word, preserving the tagged runtime
representation and object identity without inventing a raw C struct ABI for
`Option` or `Result`. The FFI suite passed `31/31`, including direct and
marshalled identity calls plus raw-struct rejection. The canonical serialization
fixtures still pass in VM and native paths; async behavior, ignored-result
diagnostics, and resource-boundary migration remain open.

#### P3-01 async checkpoint — 2026-08-31

The async behavior contract is recorded in
[`vj-runtime-option-result-async-contract-2026-08-31.md`](../../design/vj-runtime-option-result-async-contract-2026-08-31.md).
An async VJ function continues to expose a Promise, while its body result is
carried as the canonical boxed VJ value. The native task-to-Promise boundary
now unwraps the boxed Promise value exactly once before Promise lookup;
libuv timer and worker completion resolve detached Promises after releasing
the realm mutex, so await resumption cannot re-enter that lock. Native variant
matching unboxes stored tags while comparing against the raw language
discriminant. The positive fixture passed in VM and native lanes, covering a
timer await plus `Result::Ok(1)` and `Result::Err("retry")` matches; the
negative async fixture passed with both payload and return-type diagnostics.
Ignored-`Result` diagnostics, boundary migration, cancellation/fatal-error
matrix expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 ignored-result diagnostics checkpoint — 2026-08-31

The policy is recorded in
[`vj-runtime-option-result-ignored-diagnostics-contract-2026-08-31.md`](../../design/vj-runtime-option-result-ignored-diagnostics-contract-2026-08-31.md).
The owning semantic type-checker now rejects a bare expression statement whose
resolved type is the canonical applied `Result<T,E>`, while `let _ = ...`,
named bindings, matches, returns, and argument passing remain valid consumers.
The VM positive fixture passed; the VM negative fixture failed during semantic
analysis with the exact ignored-result diagnostic; and the filtered native
pipeline passed both rows (`2/2`). Boundary migration, cancellation/fatal-error
matrix expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 process-channel Option boundary checkpoint — 2026-08-31

The accepted process-channel slice is recorded in
[`vj-runtime-option-result-process-channel-contract-2026-08-31.md`](../../design/vj-runtime-option-result-process-channel-contract-2026-08-31.md).
The public `std.process.receiveFrame` boundary now returns canonical
`Option<string>`: a complete frame is `Option::Some(payload)`, while timeout,
EOF, invalid framing, invalid arguments, unsupported platforms, and closed or
wrong-kind handles are `Option::None`. The private process builtin remains an
internal raw transport and no compatibility alias was added. Unit-variant
matching was corrected in the owning IR lowering to use `IR_VARIANT_IS` for the
same tagged-object representation in both VM and native code.

The direct bytecode VM fixtures passed the Some, None, and invalid-handle
paths; separately built native executables passed the same positive and
negative fixtures; and the filtered native pipeline passed the process
contract row. Handle close remains explicit. Error classification, migration
of the remaining filesystem/network/database/package boundaries, cancellation
and fatal-error expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem directory Option boundary checkpoint — 2026-08-31

The accepted filesystem directory slice is recorded in
[`vj-runtime-option-result-filesystem-directory-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-directory-contract-2026-08-31.md).
The public `std.fs.readDirNext` boundary now returns canonical
`Option<string>`: one entry is `Option::Some(name)`, while end-of-directory,
invalid or closed handles, wrong-kind values, and unsupported enumeration are
`Option::None`. The private `_fs_read_dir_next` builtin remains an internal raw
transport and no empty-string compatibility alias was added.

The direct bytecode VM and separately built native filesystem-handle fixtures
cover `Some(name)` and `None` after explicit close; the stdlib handle checker
and native pipeline provide the same acceptance path. Error classification,
the remaining filesystem/network/database/package boundaries, cancellation
and fatal-error expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem chunk and offset Option checkpoint — 2026-08-31

The accepted filesystem chunk and offset slices are recorded in
[`vj-runtime-option-result-filesystem-chunk-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-chunk-contract-2026-08-31.md)
and
[`vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md).
The public `std.fs.readChunk` and `std.fs.tell` boundaries now return
canonical `Option` values: non-empty chunks and valid offsets are `Some`,
while EOF, invalid/closed handles, and invalid reads are `None`. Their private
raw builtins remain internal transports; no empty-string or `-1` compatibility
aliases were added.

The direct bytecode VM and separately built native filesystem-handle fixture
passed valid chunk/offset cases and the EOF/closed-handle `None` cases; the
stdlib handle checker passed both lanes. Filesystem error classification,
remaining resource-boundary migration, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.

#### P3-01 network poll Option boundary checkpoint — 2026-08-31

The accepted network poll slice is recorded in
[`vj-runtime-option-result-network-poll-contract-2026-08-31.md`](../../design/vj-runtime-option-result-network-poll-contract-2026-08-31.md).
The public `std.net.serverPoll`, `std.http.poll`, and `std.ws.poll` boundaries
now return canonical `Option<string>`: a real listener event, including the
existing shutdown control event, is `Option::Some(event)`, while timeout,
invalid/stopped server, and backend poll failure are `Option::None`. The
private raw builtin remains internal and no empty-string compatibility alias
was added.

The direct bytecode VM and separately built native fixture started a real HTTP
listener, triggered it with curl, matched `Some(event)`, replied, and checked
invalid-server `None`. The existing generated HTTP stack-leak fixture was
migrated to the same typed boundary. Network error classification, remaining
filesystem/database/package migration, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.

#### P3-01 database column-name Option boundary checkpoint — 2026-08-31

The accepted database slice is recorded in
[`vj-runtime-option-result-database-column-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-column-contract-2026-08-31.md).
The public `std.db.colName` boundary now returns canonical `Option<string>`:
a valid non-empty column name is `Option::Some(name)`, while invalid result or
column handles and unavailable names are `Option::None`. The private
`_db_col_name` builtin remains an internal raw transport and no empty-string
compatibility alias was added.

The direct bytecode VM and separately built native SQLite fixture passed the
valid `Some("id")` and invalid-index `None` paths, with explicit result and
connection cleanup. Database connection/query/value/error migration,
remaining package boundaries, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem read Result boundary checkpoint — 2026-08-31

The accepted filesystem read slice is recorded in
[`vj-runtime-option-result-filesystem-read-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-read-contract-2026-08-31.md).
The public `std.fs.readResult` boundary now returns canonical
`Result<string, object>`: a readable file is `Result::Ok(contents)`, while the
existing structured `IOError` payload is returned as `Result::Err(error)`.
The private `_fs_read_checked` builtin remains an internal implementation
boundary; no empty-string compatibility alias or second error representation
was added.

The direct bytecode VM and separately built native fixture passed the successful
temporary-file read and missing-file `Err` path, including stable `fs` domain,
`read` operation, and `notFound` code. Filesystem write/list/metadata/package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 filesystem write Result boundary checkpoint — 2026-08-31

The accepted filesystem write slice is recorded in
[`vj-runtime-option-result-filesystem-write-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-write-contract-2026-08-31.md).
The public `std.fs.writeResult` boundary now returns canonical
`Result<bool, object>`: a successful overwrite is `Result::Ok(true)`, while
the existing structured `IOError` payload is returned as `Result::Err(error)`.
The private `_fs_write_checked` builtin remains internal and no false sentinel
or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed successful
temporary-file writing with content readback and missing-parent `Err` with
stable `fs/write/notFound` fields. Remaining filesystem/database/package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 filesystem directory-list Result boundary checkpoint — 2026-08-31

The accepted directory-list slice is recorded in
[`vj-runtime-option-result-filesystem-list-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-list-contract-2026-08-31.md).
The public `std.fs.listDirResult` boundary now returns canonical
`Result<[string], object>`: an accessible directory returns `Result::Ok(entries)`
and a failed listing returns the existing structured `IOError` as
`Result::Err(error)`. The private `_fs_list_dir_checked` builtin remains
internal; no empty-array compatibility alias was added.

The direct bytecode VM and separately built native fixture passed a real
temporary directory with two entries and the missing-directory
`fs/listDir/notFound` error path. Filesystem metadata/package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 network HTTP request Result boundary checkpoint - 2026-08-31

The network request contract is recorded in
[`vj-runtime-option-result-network-http-request-contract-2026-08-31.md`](../../design/vj-runtime-option-result-network-http-request-contract-2026-08-31.md).
`std.net.httpRequestResult` now returns `Result<string, object>` and preserves
structured `net/httpRequest` errors for invalid arguments, transport failure,
and response allocation failure. The checked native path now accepts valid
empty header/body strings without confusing zero-length values with allocation
failure, then preserves backend transport errors as structured `Result::Err`.
The real local HTTP PUT fixture passed the positive request body path and the
no-server transport path through both VM and separately built native
executables. This closes only the network HTTP request Result boundary cell;
cancellation/fatal-error expansion and the aggregate P3-01 evidence gate
remain open.

#### P3-01 network HTTP POST Result boundary checkpoint — 2026-08-31

The network POST contract is recorded in
[`vj-runtime-option-result-network-http-post-contract-2026-08-31.md`](../../design/vj-runtime-option-result-network-http-post-contract-2026-08-31.md).
`std.net.httpPostResult` now returns `Result<string, object>` and preserves
structured `net/httpPost` errors for invalid arguments, transport failure, and
response allocation failure. The libhv numeric conversion root path now uses
locale-free arithmetic formatting, eliminating the macOS dynamic-image
`std::locale` invalid-free observed while constructing POST headers. The real
local HTTP server fixture passed the positive body/status path and no-server
transport path through both VM and separately built native executables. This
closes only the network POST Result boundary cell; cancellation/fatal-error
expansion and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem recursive-directory Result boundary checkpoint — 2026-08-31

The accepted recursive-directory slice is recorded in
[`vj-runtime-option-result-filesystem-mkdir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-mkdir-contract-2026-08-31.md).
The public `std.fs.mkdirAllResult` boundary now returns canonical
`Result<bool, object>`: a created directory tree is `Result::Ok(true)`, while
the existing structured `IOError` payload is returned as `Result::Err(error)`.
The private `_fs_mkdir_all_checked` builtin remains internal and no false
sentinel or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed nested
temporary-tree creation and a blocking-file `ENOTDIR` failure with stable
`fs/mkdirAll/notDirectory` fields. Remaining filesystem/database/package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 filesystem delete Result boundary checkpoint — 2026-08-31

The accepted delete slice is recorded in
[`vj-runtime-option-result-filesystem-delete-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-delete-contract-2026-08-31.md).
The public `std.fs.deleteResult` boundary now returns canonical
`Result<bool, object>`: a deleted file or directory is `Result::Ok(true)`,
while the existing structured `IOError` payload is returned as
`Result::Err(error)`. The private `_fs_delete_checked` builtin remains
internal and no false sentinel or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed real
temporary-file deletion, post-delete absence, and the second-delete
`fs/delete/notFound` error path. Remaining filesystem/database/package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 filesystem permissions Result boundary checkpoint — 2026-08-31

The accepted permission-read slice is recorded in
[`vj-runtime-option-result-filesystem-permissions-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-permissions-contract-2026-08-31.md).
The public `std.fs.permissionsResult` boundary now returns canonical
`Result<int, object>`: an accessible path is `Result::Ok(mode)`, while the
existing structured `IOError` payload is returned as `Result::Err(error)`. The
private `_fs_permissions_checked` builtin remains internal and no negative
sentinel or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed permission
reading on a real temporary file and missing-path `fs/permissions/notFound`
error handling. Remaining filesystem/database/package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem permission-update Result boundary checkpoint — 2026-08-31

The accepted permission-update slice is recorded in
[`vj-runtime-option-result-filesystem-set-permissions-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-set-permissions-contract-2026-08-31.md).
The public `std.fs.setPermissionsResult` boundary now returns canonical
`Result<bool, object>`: a successful update is `Result::Ok(true)`, while the
existing structured `IOError` payload is returned as `Result::Err(error)`. The
private `_fs_set_permissions_checked` builtin remains internal and no false
sentinel or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed a real
temporary-file permission update and missing-path `fs/setPermissions/notFound`
error handling. Remaining filesystem/database/package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem temporary-file Result boundary checkpoint — 2026-08-31

The accepted temporary-file slice is recorded in
[`vj-runtime-option-result-filesystem-temp-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-temp-file-contract-2026-08-31.md).
The public `std.fs.tempFileResult` boundary now returns canonical
`Result<string, object>`: successful creation is `Result::Ok(path)`, while the
existing structured `IOError` payload is returned as `Result::Err(error)`. The
private `_fs_temp_file_checked` builtin remains internal and no empty-string
compatibility alias was added.

The direct bytecode VM and separately built native fixture passed real
temporary-file creation with explicit cleanup and an invalid-component `Err`
path, including stable `fs/tempFile` fields and a non-empty platform error
code. Remaining filesystem/database/package migration, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem temporary-directory Result boundary checkpoint — 2026-08-31

The accepted temporary-directory slice is recorded in
[`vj-runtime-option-result-filesystem-temp-dir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-temp-dir-contract-2026-08-31.md).
The public `std.fs.tempDirResult` boundary now returns canonical
`Result<string, object>`: successful creation is `Result::Ok(path)`, while the
existing structured `IOError` payload is returned as `Result::Err(error)`. The
private `_fs_temp_dir_checked` builtin remains internal and no empty-string
compatibility alias was added.

The direct bytecode VM and separately built native fixture passed real
temporary-directory creation with explicit cleanup and an invalid-component
`Err` path, including stable `fs/tempDir` fields and a non-empty platform error
code. Remaining filesystem/database/package migration, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem file-size Result boundary checkpoint — 2026-08-31

The accepted file-size slice is recorded in
[`vj-runtime-option-result-filesystem-file-size-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-file-size-contract-2026-08-31.md).
The public `std.fs.fileSizeResult` boundary now returns canonical
`Result<int, object>`: successful metadata is `Result::Ok(size)`, while the
new direct `_fs_file_size_checked` VM/native path returns the existing
structured `IOError` as `Result::Err(error)`. The legacy `_fs_file_size`
sentinel remains only for existing callers during migration; no `-1` wrapper
or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed exact
5-byte size for a real temporary file and missing-path
`fs/fileSize/notFound` error handling. Last-modified metadata, remaining
filesystem/database/package migration, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem last-modified Result boundary checkpoint — 2026-08-31

The accepted last-modified slice is recorded in
[`vj-runtime-option-result-filesystem-last-modified-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-last-modified-contract-2026-08-31.md).
The public `std.fs.lastModifiedResult` boundary now returns canonical
`Result<int, object>`: successful metadata is `Result::Ok(timestamp)`, while
the new direct `_fs_last_modified_checked` VM/native path returns the existing
structured `IOError` as `Result::Err(error)`. The legacy
`_fs_last_modified` sentinel remains only for existing callers during
migration; no `-1` wrapper or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed a real
temporary file timestamp and missing-path `fs/lastModified/notFound` error
handling. Remaining boolean/sentinel filesystem boundaries,
database/package migration, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem is-file Result boundary checkpoint — 2026-08-31

The accepted regular-file classification slice is recorded in
[`vj-runtime-option-result-filesystem-is-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-file-contract-2026-08-31.md).
The public `std.fs.isFileResult` boundary now returns canonical
`Result<bool, object>`: `Result::Ok(true)` for a regular file,
`Result::Ok(false)` for an existing non-file such as a directory, and the
structured `IOError` as `Result::Err(error)` when `stat` fails. The new direct
`_fs_is_file_checked` VM/native path preserves this distinction; the legacy
`_fs_is_file` boolean remains only for existing callers during migration.

The direct bytecode VM and separately built native fixture passed real-file,
real-directory, and missing-path `fs/isFile/notFound` cases. Remaining
boolean/sentinel filesystem boundaries, database/package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem is-directory Result boundary checkpoint — 2026-08-31

The accepted directory classification slice is recorded in
[`vj-runtime-option-result-filesystem-is-dir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-dir-contract-2026-08-31.md).
The public `std.fs.isDirResult` boundary now returns canonical
`Result<bool, object>`: `Result::Ok(true)` for a directory,
`Result::Ok(false)` for an existing non-directory such as a regular file, and
the structured `IOError` as `Result::Err(error)` when `stat` fails. The new
direct `_fs_is_dir_checked` VM/native path preserves this distinction; the
legacy `_fs_is_dir` boolean remains only for existing callers during
migration.

The direct bytecode VM and separately built native fixture passed real-directory,
real-file, and missing-path `fs/isDir/notFound` cases. Remaining copy/rename
and other boolean/sentinel filesystem boundaries, database/package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem copy-file Result boundary checkpoint — 2026-08-31

The accepted file-copy slice is recorded in
[`vj-runtime-option-result-filesystem-copy-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-copy-file-contract-2026-08-31.md).
The public `std.fs.copyFileResult` boundary now returns canonical
`Result<bool, object>`: successful copying and stream closure return
`Result::Ok(true)`, while the direct `_fs_copy_file_checked` VM/native path
returns the structured `IOError` as `Result::Err(error)`. The legacy
`_fs_copy_file` boolean remains only for existing callers during migration;
no `false` wrapper or compatibility alias was added.

The direct bytecode VM and separately built native fixture passed real
temporary-file copy/readback and missing-source `fs/copyFile/notFound` error
handling. Remaining rename and other boolean/sentinel filesystem boundaries,
database/package migration, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

#### P3-01 database connection Result boundary checkpoint — 2026-08-31

The accepted database connection slice is recorded in
[`vj-runtime-option-result-database-connect-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-connect-contract-2026-08-31.md).
The public `std.db.connectResult` boundary now returns canonical
`Result<int, object>`: a real SQLite connection is `Result::Ok(handle)`, while
an empty URL, an unavailable driver, or a SQLite connection failure is
`Result::Err(error)` with stable DB domain, operation, URL, classification,
message, and native-code fields. The VM/native checked paths share the
connection handle allocator and raise the structured error directly; they do
not call the legacy sentinel builtin or infer an error from `-1`.

The direct bytecode VM and separately built native fixture passed the real
SQLite success case plus `unsupportedDriver` and `invalidConnectionString`
failure cases, with explicit connection close. The database inventory and
LLVM builtin registry checks also passed. Remaining database execution/query,
value/error, package migration, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

#### P3-01 database execution Result boundary checkpoint — 2026-08-31

The accepted database execution slice is recorded in
[`vj-runtime-option-result-database-exec-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-exec-contract-2026-08-31.md).
The public `std.db.execResult` boundary now returns canonical
`Result<int, object>`: successful DDL/DML is `Result::Ok(affectedRows)`,
including `Ok(0)`, while invalid arguments, invalid connections, and
driver preparation/step failures are `Result::Err(error)` with stable DB
fields and the owning native error code. The checked VM/native paths execute
through the preparation/execution owner and capture the driver error code
before releasing the statement; they do not call the legacy sentinel builtin.

The direct bytecode VM and separately built native fixture passed the real
SQLite `Ok(0)` DDL case, malformed-SQL `executionFailed` case, and
invalid-connection `invalidConnection` case. The database inventory check
passed with 32 public functions. Remaining database query/parameter/value
migration, package migration, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

#### P3-01 database query Result boundary checkpoint — 2026-08-31

The accepted database query slice is recorded in
[`vj-runtime-option-result-database-query-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-query-contract-2026-08-31.md).
The public `std.db.queryResult` boundary now returns canonical
`Result<int, object>`: successful SELECT execution is `Result::Ok(resultHandle)`
with caller-owned result/statement cleanup through `resultFree`, while invalid
arguments, invalid connections, preparation/query failures, and result-handle
allocation failures are `Result::Err(error)` with stable DB fields and the
owning native error code. The checked VM/native paths own query preparation,
result allocation, and failure cleanup directly; they do not call the legacy
sentinel builtin.

The direct bytecode VM and separately built native fixture passed the real
SQLite query/value/result-free case, malformed-SQL `queryFailed` case, and
invalid-connection `invalidConnection` case. The database inventory check
passed with 33 public functions. Remaining database parameter/value migration,
package migration, cancellation/fatal-error expansion, and the aggregate
P3-01 evidence gate remain open.

#### P3-01 database parameterized execution Result boundary checkpoint — 2026-08-31

The accepted parameterized execution slice is recorded in
[`vj-runtime-option-result-database-exec-params-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-exec-params-contract-2026-08-31.md).
The public `std.db.execParamsResult` boundary now accepts the documented
`[any]` parameter array and returns canonical `Result<int, object>`: successful
DDL/DML is `Result::Ok(affectedRows)`, while invalid connections, invalid
parameter-array values, parameter binding failures, and preparation/execution
failures are structured `Result::Err(error)` values. The checked VM/native
paths validate and bind through the owning statement path directly, release
the statement on every failure, and do not call the legacy sentinel builtin.

The direct bytecode VM and separately built native fixture passed a real
SQLite parameterized INSERT, invalid-connection `invalidConnection`, and
malformed-SQL `executionFailed`. The database inventory check passed with 35
public functions. Remaining database query/value migration, package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 database parameterized query Result boundary checkpoint — 2026-08-31

The accepted parameterized query slice is recorded in
[`vj-runtime-option-result-database-query-params-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-query-params-contract-2026-08-31.md).
The public `std.db.queryParamsResult` boundary now accepts the documented
`[any]` parameter array and returns canonical `Result<int, object>`:
successful queries return a caller-owned result handle in `Result::Ok`, while
invalid connections, invalid parameter arrays, parameter binding failures,
query preparation/execution failures, and result allocation failures return
structured `Result::Err(error)` values. The checked VM/native paths perform
parameter binding and result ownership directly, release failed statements,
and do not call the legacy sentinel builtin.

The direct bytecode VM and separately built native fixture passed a real
SQLite parameterized value query, an empty result, malformed-SQL `queryFailed`,
and invalid-connection `invalidConnection`; the database inventory check passed
with 35 public functions and the checked builtin registered in LLVM. Remaining
database value conversion, package migration, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 database string-value Option boundary checkpoint — 2026-08-31

The accepted string-value slice is recorded in
[`vj-runtime-option-result-database-string-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-string-value-contract-2026-08-31.md).
The public `std.db.getStrResult` boundary now returns canonical
`Option<string>`: present text, including a valid empty string, is
`Option::Some(value)`, while SQL NULL, invalid columns, and invalid result
handles are `Option::None`. The checked VM/native paths preserve the driver's
null pointer as the runtime null value and box only real returned text; they do
not infer absence from the legacy empty-string getter.

The direct bytecode VM and separately built native fixture passed real SQLite
empty-text `Some("")`, SQL NULL, invalid-column, and invalid-result cases;
the database inventory check passed with 36 public functions and the checked
builtin registered in LLVM. Remaining database value conversion, package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 database integer-value Option boundary checkpoint — 2026-08-31

The accepted integer-value slice is recorded in
[`vj-runtime-option-result-database-integer-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-integer-value-contract-2026-08-31.md).
The public `std.db.getIntResult` boundary now returns canonical `Option<int>`:
present integers, including zero, are `Option::Some(value)`, while SQL NULL,
invalid columns, and invalid result handles are `Option::None`. The checked
VM/native paths inspect the driver's null state before boxing a valid integer
and do not infer absence from the legacy zero-returning getter.

The direct bytecode VM and separately built native fixture passed real SQLite
`Some(0)`, `Some(42)`, SQL NULL, invalid-column, and invalid-result cases; the
database inventory check passed with 37 public functions and the checked
builtin registered in LLVM. Remaining database value conversion, package
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 database result-iteration Option boundary checkpoint — 2026-08-31

The accepted result-iteration slice is recorded in
[`vj-runtime-option-result-database-next-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-next-contract-2026-08-31.md).
The public `std.db.nextResult` boundary now returns canonical `Option<bool>`:
`Some(true)` advances to a row, `Some(false)` represents EOF, and `None`
represents an invalid or closed result handle. The checked VM/native paths
validate the result slot before invoking the driver and preserve EOF separately
from invalid ownership; they do not infer invalid state from the legacy bool.

The direct bytecode VM and separately built native fixture passed real SQLite
two-row iteration, EOF, released-handle, and invalid-handle cases; the database
inventory check passed with 38 public functions and the checked builtin
registered in LLVM. Remaining database value conversion, package migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 database floating-point-value Option boundary checkpoint — 2026-08-31

The accepted floating-point value slice is recorded in
[`vj-runtime-option-result-database-float-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-float-value-contract-2026-08-31.md).
The public `std.db.getFloatResult` boundary now returns canonical
`Option<float>`: present SQL REAL values, including `0.0`, are `Some(value)`,
while SQL NULL, invalid columns, and invalid or closed result handles are
`None`. The VM and native checked paths ask the database owner for null state
before conversion; native floating-point boxing preserves the canonical VJ
IEEE-754 value representation.

The direct bytecode VM and separately built native fixture passed real SQLite
`Some(0.0)`, `Some(1.5)`, SQL NULL, invalid-column, and invalid-result cases;
the database inventory check passed with 39 public functions and the checked
builtin registered in LLVM. Remaining database blob/bool value conversion,
package migration, cancellation/fatal-error expansion, and the aggregate
P3-01 evidence gate remain open.

#### P3-01 database boolean-value Option boundary checkpoint — 2026-08-31

The accepted boolean value slice is recorded in
[`vj-runtime-option-result-database-bool-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-bool-value-contract-2026-08-31.md).
The public `std.db.getBoolResult` boundary now returns canonical
`Option<bool>`: present SQL boolean encodings, including `false`, are
`Some(value)`, while SQL NULL, invalid columns, and invalid or closed result
handles are `None`. The VM and native checked paths ask the database owner for
null state before conversion and use the canonical tagged boolean value.

The direct bytecode VM and separately built native fixture passed real SQLite
`Some(false)`, `Some(true)`, SQL NULL, invalid-column, and invalid-result
cases; the database inventory check passed with 40 public functions and the
checked builtin registered in LLVM. Remaining database blob value conversion,
package migration, cancellation/fatal-error expansion, and the aggregate
P3-01 evidence gate remain open.

#### P3-01 database boolean-value Option boundary checkpoint — 2026-08-31

The accepted boolean value slice is recorded in
[`vj-runtime-option-result-database-bool-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-bool-value-contract-2026-08-31.md).
The public `std.db.getBoolResult` boundary now returns canonical
`Option<bool>`: present SQL boolean encodings, including `false`, are
`Some(value)`, while SQL NULL, invalid columns, and invalid or closed result
handles are `None`. The VM and native checked paths ask the database owner for
null state before conversion and use the canonical tagged boolean value.

The direct bytecode VM and separately built native fixture passed real SQLite
`Some(false)`, `Some(true)`, SQL NULL, invalid-column, and invalid-result
cases; the database inventory check passed with 40 public functions and the
checked builtin registered in LLVM. Remaining database blob value conversion,
package migration, cancellation/fatal-error expansion, and the aggregate
P3-01 evidence gate remain open.

### VJ-RUNTIME-SUPERSET-P3-02 — Resource ownership and explicit close

- [x] Inventory all externally-owned handles.
- [x] Define owned, borrowed, moved, closed, and invalid states.
- [x] Add deterministic cleanup through `defer`/RAII-compatible runtime paths.
- [x] Emit invalid-use diagnostics after move or close.
- [x] Make ownership transfer across task, worker, FFI, and snapshot boundaries
  explicit.
- [x] Evidence gate: double close, use-after-close, leak on error, cancellation,
  process shutdown, and forced worker termination.

#### P3-02 aggregate evidence gate checkpoint - 2026-08-31

The complete P3-02 cross-resource evidence gate passed through
`scripts/checks/language/check_vj_resource_types_vm_native.sh` against the
fresh ReleaseFast dynamic artifact. Its contract checks and source-backed
VM/native lanes covered all inventoried filesystem, socket, process/channel,
task, database, typed-collection, FFI, worker, watcher, debug-server, and
Workflow snapshot ownership slices, including invalid-use, abandoned cleanup,
task close, cancellation, and process shell-rejection negatives. The process
negative checker now fixes its source root so the result is not contaminated by
an installed module-pack. This closes P3-02; P3-03 is the next ordered task.

#### P3-02 externally-owned handle inventory checkpoint - 2026-08-31

The cross-layer inventory is recorded in
[`vj-runtime-resource-handle-inventory-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-inventory-contract-2026-08-31.md).
It identifies the maintained VM/native owners for file and directory handles,
VM sockets, native HTTP/TCP ids, child processes/channels, database handles,
FFI objects, async/task records, event-loop callbacks, compiler workers, file
watchers/hot reload, and debug-server streams/sockets. It also explicitly
excludes GC-managed memory, snapshot data, ordinary heap objects, and vendor
resources instead of treating them as handles.

The new source-backed inventory checker passed all positive owner/release
anchors and its negative exclusion rows. Existing focused VM/native or C++
lanes also passed the positive and negative resource observations for
filesystem open/close, sockets, processes, tasks, database close/result
release, typed collection release, and FFI cleanup. This closes only the
P3-02 inventory child; state transitions, deterministic cleanup, invalid-use
diagnostics, and cross-boundary transfer remain open.

#### P3-02 ownership state vocabulary checkpoint - 2026-08-31

The canonical lifecycle vocabulary is recorded in
[`vj-runtime-resource-handle-state-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-state-contract-2026-08-31.md)
and implemented by `vj::runtime::ownership::HandleState` in
`include/vj/runtime/ownership.hpp`. `Owned`, `Borrowed`, `Moved`, `Closed`,
and `Invalid` are distinct: borrowed views cannot release, moved sources
cannot operate, closed identities cannot reopen, and failed acquires have no
cleanup obligation.

The source-backed state checker and C++20 enum static assertions passed. The
existing focused VM/native and C++ resource lanes also observed the positive
and negative lifecycle boundaries for filesystem, sockets, processes, tasks,
database handles, collections, and FFI. This closes only the P3-02 state
vocabulary child; deterministic cleanup, invalid-use diagnostics, and transfer
across task/worker/FFI/snapshot boundaries remain open.

#### P3-02 native socket deterministic cleanup checkpoint - 2026-08-31

The native socket cleanup contract is recorded in
[`vj-runtime-resource-handle-cleanup-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-cleanup-contract-2026-08-31.md).
`native_socket_register` now registers runtime shutdown before admitting a
socket record, and `native_socket_cleanup_impl` closes and deletes every
abandoned TCP/UDP record under the registry mutex before clearing the table.
The explicit close path shares the same descriptor-release helper, so runtime
shutdown does not create a second cleanup behavior.

The focused native ABI test passed an unclosed listener through runtime
cleanup, stale-token rejection, port rebinding, explicit close of the rebound
listener, and repeated cleanup. The existing source-backed VM and separately
built native `std.socket` loopback/failure fixtures also passed. This closes
only the native socket cleanup slice; filesystem, process, database, FFI, task,
worker, watcher, debug-server, and broader `defer`/RAII cleanup remain open.

#### P3-02 async/task RAII cleanup checkpoint - 2026-08-31

The async cleanup contract is recorded in
[`vj-runtime-resource-handle-async-raii-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-async-raii-contract-2026-08-31.md).
The existing `FutureGuard`, `PromiseGuard`, and `ExecutorGuard` ownership
wrappers are now exercised through scope cleanup and move transfer in the
source-backed async runtime test. Future retain/release remains shared;
promise and executor ownership remains move-only, while the native task
registry keeps its own shutdown cleanup owner.

The focused async suite passed `62/62`, including cancellation, executor
shutdown, queued-task release, and worker completion cases. This closes only
the async/task RAII cleanup slice; workers, watchers, debug-server, and broader
`defer`/RAII cleanup remain open.

#### P3-02 compiler-worker RAII cleanup checkpoint - 2026-08-31

The compiler-worker cleanup contract is recorded in
[`vj-runtime-resource-handle-compiler-worker-raii-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-compiler-worker-raii-contract-2026-08-31.md).
`CompilerWorkerPoolGuard` now has native scope/move evidence covering worker
join, queued input destruction, and release of an unpolled result payload;
`CompilerArtifactGuard` remains the corresponding result owner. The existing
cancellation test covers the negative queued-generation path.

The focused compiler-worker suite passed `3/3`. This is a host-only compiler
pool and has no VM ownership ABI, so VM evidence is not applicable to this
slice. This closes only compiler-worker RAII cleanup; watchers, debug-server,
invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate
remain open.

#### P3-02 watcher and hot-reload RAII cleanup checkpoint - 2026-08-31

The watcher cleanup contract is recorded in
[`vj-runtime-resource-handle-watcher-raii-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-watcher-raii-contract-2026-08-31.md).
The existing `FileWatcherGuard` and `HotReloadGuard` now have source-backed
move and scope cleanup evidence. Their existing destroy owners stop/join the
watcher before releasing platform handles and callback-dependent hot-reload
state.

The focused hot-reload suite passed `19/19` with real VM and platform watcher
creation, file-change/compile-failure positives, and null-safety negatives.
The standalone target's missing runtime linkage was repaired at the build
owner: shutdown, yyjson, memory-profile, diagnostic profile, and optional
backend-integrity sources are now linked explicitly. This closes only the
watcher/hot-reload RAII slice; debug-server resources, invalid-use diagnostics,
transfer boundaries, and the aggregate P3-02 gate remain open.

#### P3-02 debug-server RAII cleanup checkpoint - 2026-08-31

The debug-server cleanup contract is recorded in
[`vj-runtime-resource-handle-debug-server-raii-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-debug-server-raii-contract-2026-08-31.md).
`DebugServerGuard` now has runtime evidence through the installed debug
backend: a real server created over temporary FILE streams is moved and
released at scope exit, exercising the existing cancel, VM-thread join,
diagnostics-session close, listener unregister, breakpoint-storage release,
and owned-socket cleanup path.

The focused diagnostics ABI suite passed. Its existing invalid and unsupported
request negatives also passed. The runtime resolver now honors explicit
`VJ_ARTIFACT_ROOT`, and the test target depends on formal install so the
backend is actually present. This closes only debug-server RAII cleanup;
invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate
remain open.

#### P3-02 task invalid-use diagnostics checkpoint - 2026-08-31

The task invalid-use contract is recorded in
[`vj-runtime-resource-handle-invalid-use-task-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-invalid-use-task-contract-2026-08-31.md).
The canonical task-close fixture now asserts that both abandoned and
completed handles report the stable `"invalid"` state after close, alongside
the existing non-live and repeated-close negatives. The VM owner path was
fixed so a closed task-shaped value follows the same invalid-state diagnostic
as the native owner, while non-task type errors remain unchanged.

The maintained task-close matrix passed through both the source-backed VM and
separately built native executable. This closes only task-token invalid-use
diagnostics; other resource domains, transfer boundaries, and the aggregate
P3-02 evidence gate remain open.

#### P3-02 VM task-boundary ownership transfer checkpoint - 2026-08-31

The task transfer contract is recorded in
[`vj-runtime-resource-handle-task-transfer-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-task-transfer-contract-2026-08-31.md).
VM task admission now explicitly records that caller `callee`/`args` storage is
borrowed only during submission, managed values are rooted in the owned
`VjVMTaskCall` before queue admission, and the returned future is one shared
observation reference that can move into `vj::FutureGuard`. The existing
task-record settlement, cancellation, and teardown owners remain responsible
for terminal root release.

The static contract checker passed. The fresh VM test binary compiled and
passed every task-bridge row, including the queued closure graph surviving GC
and cancellation-before-pump negative, before the larger runner reached an
unrelated pre-existing mid-tier shape assertion. The source-backed task
VM/native parity matrix passed lifecycle, failure, cancellation, timeout,
close, and cross-module rows. This closes only the VM task boundary of P3-02
ownership transfer; worker, FFI, snapshot, and aggregate P3-02 evidence remain
open.

#### P3-02 compiler-worker result transfer checkpoint - 2026-08-31

The worker transfer contract is recorded in
[`vj-runtime-resource-handle-worker-transfer-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-worker-transfer-contract-2026-08-31.md).
Submitted input now states the queue/job's move-only release obligation, a
worker callback borrows input only until return, and a polled artifact moves
its release obligation to the caller. `take_payload` is explicitly a second
move: it clears the artifact destructor hook and a second take returns `NULL`.

The static worker-transfer checker passed. The focused native compiler-worker
suite passed `4/4`, including input-to-job, artifact-to-caller, payload move and
caller release, second-take negative, and queued-generation cancellation rows.
VM evidence is not applicable because this host compiler pool has no VJ VM
ownership ABI. This closes only the compiler-worker result transfer slice;
FFI, snapshot, and aggregate P3-02 evidence remain open.

#### P3-02 FFI ownership transfer checkpoint - 2026-08-31

The FFI transfer contract is recorded in
[`vj-runtime-resource-handle-ffi-transfer-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-ffi-transfer-contract-2026-08-31.md).
The shared ownership vocabulary now distinguishes move-only context and
registered-descriptor owners from borrowed `FFI_TYPE_VJ_VALUE` words and
separately-owned function signatures. `FfiContextGuard` move evidence proves
the context destroy obligation transfers once; the FFI value identity path
proves marshalling copies only a borrowed value word.

The static FFI-transfer checker passed. The focused native FFI suite passed
`31/31`, and the fresh C++20 runtime wrapper suite passed `7392/7392`. Existing
unsupported raw-struct ABI negatives and context registration/destruction
rows remain green. VM evidence is not applicable to this host FFI C ABI test
owner; VM-facing calls use the same borrowed-value rule. This closes only the
FFI transfer slice; snapshot and aggregate P3-02 evidence remain open.

#### P3-02 Workflow snapshot ownership transfer checkpoint - 2026-08-31

The snapshot transfer contract is recorded in
[`vj-runtime-resource-handle-snapshot-transfer-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-snapshot-transfer-contract-2026-08-31.md).
Workflow snapshot creation, deserialization, and state-store load now have an
explicit move-only caller owner; serialize output buffers, restore inputs, and
state-store save inputs are borrowed for the call, with the store copying the
serialized payload. The C++20 snapshot guards are used by both the
source-backed VM MAP/compensation fixture and the native retry/state-store
fixture. Each fixture proves guard move leaves the source empty and rejects a
too-small output buffer before the valid serialize/deserialize/restore path.

The focused contract checker passed. With a freshly built current Release
dynamic artifact, the native retry source host gate passed, and the fresh
single-thread VM target passed with `15/15` build steps and the executable
successfully run. The retry native gate also now links the owning
`libvj_workflow.a` and supports the installed dynamic core/application runtime
layout; this is a gate-link correction, not a runtime compatibility path.
This closes only the Workflow snapshot transfer slice of P3-02 ownership
transfer; deterministic evidence aggregation and the remaining P3-02 parent
children remain open.

#### P3-02 native process teardown lifetime correction checkpoint - 2026-08-31

The process cleanup contract now records that the registry mutex and container
must outlive C++ static destruction because aggregate runtime cleanup is an
`atexit` owner. The existing process VM/native positive, negative, and shell
rejection matrix first reproduced the teardown `std::system_error` and then
passed after the registry storage moved to process-lifetime owners. This is a
direct cleanup-owner correction; no shell fallback or close shim was added.
The focused process shutdown evidence and broader aggregate gate remain open
until the complete P3-02 matrix is rerun.

#### P3-02 process negative evidence source-root correction checkpoint - 2026-08-31

The process negative VM/native checker now explicitly exports the maintained
`stdlib/std` source root before compiling `tests/misc/testProcessNegative.vj`.
Without that declaration, an installed module-pack could satisfy the import and
leave the VM lane executing stale process-module bytecode; the same checker
passed in both VM and separately built native lanes after the source root was
fixed. This closes only the evidence-harness correction; the P3-02 aggregate
gate remains open until the full cross-resource matrix is rerun.

#### P3-02 native socket teardown lifetime correction checkpoint - 2026-08-31

The socket cleanup contract now records that the registry mutex and container
must outlive C++ static destruction because aggregate runtime cleanup is an
`atexit` owner. The socket VM/native loopback and failure matrix first
reproduced the teardown `std::system_error` and then passed after the registry
storage moved to process-lifetime owners. This is a direct cleanup-owner
correction; no close/reopen shim or alternate socket path was added. The
focused native runtime shutdown evidence remains the separate P3-02 cleanup
row, and the broader aggregate gate remains open.

#### P3-02 native process deterministic cleanup checkpoint - 2026-08-31

The process cleanup contract is recorded in
[`vj-runtime-resource-handle-process-cleanup-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-process-cleanup-contract-2026-08-31.md).
Successful process and process-channel acquisition now registers runtime
shutdown before admitting a `NativeProcessRecord`. `process_cleanup_impl`
reaps or terminates abandoned children, closes owned channel descriptors, and
clears the process registry; explicit close shares the same release helper.

The focused native ABI test passed abandoned `/bin/cat` channel cleanup,
stale channel/process/close rejection, and repeated cleanup. The source-backed
VM and separately built native process positive, negative, and shell-rejection
matrices also passed. This closes only the native process cleanup slice;
database, FFI, task, worker, watcher, debug-server, and broader `defer`/RAII
cleanup remain open.

#### P3-02 FFI context RAII cleanup checkpoint - 2026-08-31

The FFI RAII cleanup contract is recorded in
[`vj-runtime-resource-handle-ffi-raii-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-ffi-raii-contract-2026-08-31.md).
The existing move-only `FfiContextGuard` is now exercised as the owner in the
C++20 context registry test. Scope exit calls `ffi_context_destroy`, whose
context owner releases its libraries, registered types, and bound functions;
move/reset semantics remain explicit and VM-local.

The C++20 runtime context test and existing FFI suite/static guard assertions
passed. This closes only the existing FFI RAII cleanup slice; async tasks,
workers, watchers, debug-server resources, and broader `defer`/RAII cleanup
remain open.

#### P3-02 native database deterministic cleanup checkpoint - 2026-08-31

The database cleanup contract is recorded in
[`vj-runtime-resource-handle-database-cleanup-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-database-cleanup-contract-2026-08-31.md).
The aggregate native runtime teardown now invokes the existing
`native_db_cleanup_impl` owner after process cleanup; its ordered release
closes statements/results before connections and pools. The DB table owner is
reset, and its existing process-exit hook remains intact.

The focused native ABI test passed abandoned in-memory SQLite connection
cleanup, active-handle count zero, stale close rejection, and repeated cleanup.
The source-backed VM and separately built native `testDbCloseAbandoned` fixture
also passed. This closes only the native database cleanup slice; FFI, task,
worker, watcher, debug-server, and broader `defer`/RAII cleanup remain open.

#### P3-02 native filesystem deterministic cleanup checkpoint - 2026-08-31

The filesystem cleanup contract is recorded in
[`vj-runtime-resource-handle-filesystem-cleanup-contract-2026-08-31.md`](../../design/vj-runtime-resource-handle-filesystem-cleanup-contract-2026-08-31.md).
`native_fs_register` now registers runtime shutdown before admitting a file or
directory record, and the existing `fs_handle_cleanup_impl` closes and deletes
all abandoned records under the filesystem registry mutex. Explicit close and
runtime cleanup share `native_fs_release_record`, so each stream or directory
iterator is released exactly once.

The focused native ABI test passed an unclosed file through runtime cleanup,
stale-token rejection, same-path reopen, explicit close of the reopened file,
temporary-path removal, and repeated cleanup. The source-backed VM and
separately built native filesystem open Result positive/invalid negative matrix
also passed. This closes only the native filesystem cleanup slice; process,
database, FFI, task, worker, watcher, debug-server, and broader `defer`/RAII
cleanup remain open.

### VJ-RUNTIME-SUPERSET-P3-03 — Borrowed Request/Response views

- [x] Define a borrowed view over an owner-local `RequestFrame` and response
  sink without materializing public aggregate values on the normal hot path.
- [x] Prohibit storing borrowed request/response views in globals, heap objects,
  detached tasks, or post-request callbacks.
- [x] Define the rule for borrowing across `await`: either copy an owned value
  or suspend the owning frame with an explicit lifetime state.
- [x] Define fallback behavior for unsupported handlers and deoptimization
  reconstruction.
- [x] Evidence gate: real VJBlog `/api/posts`, middleware, error, async, abort,
  and request-scope escape fixtures; synthetic sidecar evidence is insufficient.

#### P3-03 owner-local frame borrow contract checkpoint - 2026-08-31

The first P3-03 boundary is recorded in
[`vj-runtime-http-frame-borrow-contract-2026-08-31.md`](../../design/vj-runtime-http-frame-borrow-contract-2026-08-31.md).
`VjHttpRequestFrame` and `VjHttpResponseSink` are owner-local, move-only ABI
objects; the fixed native entry receives borrowed pointers and borrowed
transport/commit slices. The frame entry is selected before constructing the
public managed `Request` aggregate, and the sink owns only its terminal state,
not response payload bytes.

The contract checker passed. Fresh-cache `test-cpp20-runtime` passed `8073/8073`
tests. Against a clean current-source ReleaseFast dynamic artifact,
`check_native_http_json_shape_plan.sh` passed real listener requests and
observed `frame=1` for the shape-plan routes; the request-scope global escape
fixture passed its promotion/escape assertions; and the raw frame benchmark
completed the `vj-raw-frame-native` lane. Ordinary VJ source handlers also
completed the benchmark's VM source lane; the raw frame C++ callback ABI is
intentionally native-only, so VM parity for that ABI is not claimed here.
This closes only the first P3-03 borrowed-view definition slice; escape,
`await`, fallback/deoptimization, and the real VJBlog aggregate gate remain
open.

#### P3-03 borrowed view escape rejection checkpoint - 2026-08-31

The second P3-03 boundary is now enforced at the IR owner boundary. Every
`*any` parameter is tracked as a borrowed root through loads, casts, pointer
arithmetic, and local allocas. Global/aggregate stores, closure captures,
returns, interface calls, and unknown calls are rejected with
`Borrowed pointer parameter cannot escape`; only path-verified `std/net` frame
accessors and terminal response calls carry the trusted HTTP effects. The
shared `HttpFrameOwnership` vocabulary records global, heap, detached-task,
and post-request callback storage as prohibited.

Positive and negative evidence passed: the static contract checker passed;
fresh-cache `test-cpp20-runtime` passed `7981/7981`; the fresh ReleaseFast
artifact built the existing native frame route; the three negative fixtures
for global, closure/heap, and unknown-call escape each failed in both native
`build` and VM `run` with the required diagnostic; and the benchmark completed
both the ordinary VM source lane and `vj-raw-frame-native` (2861.998 req/s in
the one-round, four-request proof run). This closes only the P3-03 escape
rejection slice; borrowing across `await`, fallback/deoptimization, and the
real VJBlog aggregate gate remain open.

#### P3-03 borrow-across-await checkpoint - 2026-08-31

The raw frame/sink ABI is synchronous and has no suspended-owner lifetime
state. The owning IR boundary therefore rejects any async activation with a
raw `*any` frame or sink parameter using
`Borrowed pointer parameter cannot escape an await suspension`. A future
async route must first read and promote the needed method/path/header/body or
response data into an owned managed value; raw frame, sink, and transport
slices are never implicitly extended across `await`.

The shared ownership vocabulary and ABI assertions record this rule. The
async pointer negative fixture failed in both native `build` and VM `run`,
alongside the global, closure, and unknown-call negatives; the ordinary async
control-flow VM fixture passed `ASYNC_AWAIT_CONTROL_FLOW_OK`; fresh-cache
`test-cpp20-runtime` passed `7862/7862`; and a fresh ReleaseFast benchmark
completed both the VM source lane and `vj-raw-frame-native` (`3553.581 req/s`
in the one-round, four-request proof run). This closes only the P3-03
borrow-across-await rule; fallback/deoptimization and the real VJBlog
aggregate gate remain open.

#### P3-03 fallback/deoptimization reconstruction checkpoint - 2026-08-31

The native route boundary now has two explicit entry modes:
`managed_aggregate` and `borrowed_frame`. Unsupported or unplanned handlers
remain on the canonical managed dispatcher. If a selected compiler-emitted
sidecar fails before the sink becomes terminal, the same owner-local frame
context is promoted once into managed `Request`/`Response` values and the
retained ordinary handler identity is invoked exactly once. Pure frame-only
handlers have no aggregate identity; their failure goes through the managed
error response path and remains terminal. No transport reread, second frame
attempt, compatibility shim, or alternate handler implementation is used.

The contract is recorded in
[`vj-runtime-http-frame-borrow-contract-2026-08-31.md`](../../design/vj-runtime-http-frame-borrow-contract-2026-08-31.md)
and bound by `VjHttpRouteEntryMode`, `VjHttpRouteFallbackReason`, and
`VjHttpRouteFallbackContract` in
`include/vj/runtime/vj_http_execution_frame.hpp`. The native callback now
implements the sidecar reconstruction and emits
`deopt=managed_reconstruct`; unplanned routes emit
`fallback=unplanned_route` before canonical aggregate dispatch.

Verification evidence: the contract checker passed; fresh-cache
`test-cpp20-runtime` passed `7877/7877`; the current-source ReleaseFast
dynamic artifact passed the real native JSON shape-plan listener, including
`/mismatch/42` managed fallback output and its `frame=0 entry=managed_aggregate`
trace, and the native middleware plan passed; the VM route builder control
passed. This closes only the P3-03 fallback/deoptimization definition slice;
the real VJBlog `/api/posts`, middleware/error/async/abort, and request-scope
aggregate evidence gate remains open.

#### P3-03 split-worker source hydration checkpoint - 2026-08-31

The first real VJBlog aggregate probe exposed a separate runtime/compiler
boundary defect before its request evidence could be collected: a module-cache
worker used a read-only loader view, but native-tier promotion of an
interface-only module attempted to reload source through that same view. The
worker now creates a private mutable loader and cache for source hydration;
the shared semantic graph remains read-only and is never concurrently mutated.
The target module is loaded as a root compile request rather than as an import
from the CLI entry, so the self-import guard remains reserved for actual import
edges.

Verification evidence: a current ReleaseFast compiler rebuilt the VJBlog
module graph from a clean run-cache with 31 source-backed modules and executed
`vjblog/migrate.vj` successfully; the existing module-loader suite passed
`60/60` plus `35/35` edge cases, including the read-only mutation negative;
the native VJBlog API artifact then served four real `GET /api/posts` requests
with HTTP 200 and clean shutdown, and the VM/source lane served four real
`GET /api/posts` requests with HTTP 200 and clean shutdown. The source lane's
module-cache refresh rebuilt all 84 modules, proving the worker path rather
than a cache-disabled run. This checkpoint does not close the P3-03 evidence
gate: middleware, error, async, abort, and request-scope rows remain open.

#### P3-03 VJBlog middleware native parity checkpoint - 2026-08-31

The real VJBlog middleware row is now proven on both execution lanes. The
source-backed VM listener, after formal migration on a clean temporary runtime,
returned `/health` 200 with request ID and `X-Content-Type-Options`,
`/api/posts` 200 with request ID and `Cache-Control: no-store`, configured-origin
`OPTIONS /api/posts` 204 with the exact origin and allowed methods, and a
disallowed origin 403 with `origin_not_allowed`. The separately rebuilt native
listener passed the same four checks (`4/4`) on the same provisioned runtime;
its route-plan trace shows managed app middleware running before both planned
routes and the disallowed request terminating at 403. Isolated
`test-cpp20-runtime` passed `7870/7870`, and the native VJBlog API/migration
artifacts rebuilt successfully.

The root cause was in the integrated native callback: it read `App` fields 6/7
(`settings`/`locals`) instead of cached transport header fields 8/9, omitting
native default headers; and it entered the direct-handler branch whenever a
planned route had no frame middleware, bypassing managed app transport policy.
The callback now reads the trailing cached fields and enters the owner-local
frame path whenever app or route managed middleware is present, then invokes
the planned handler. No compatibility shim or alternate policy was added. This
closes only the P3-03 middleware row; the aggregate gate remains open for
error, async, abort, request-scope escape, and complete VM/native coverage.

#### P3-03 VJBlog error parity checkpoint - 2026-08-31

The real VJBlog error row now passes on both execution lanes. With the same
provisioned temporary runtime, the source-backed VM listener returned 404
`not_found` for `/api/does-not-exist`, 405 `method_not_allowed` for
`POST /api/posts`, and 400 `invalid_query` for `/api/search`; the responses
retained the expected JSON bodies, request ID where supplied, no-store policy,
and security headers. The separately rebuilt native listener returned the same
three status/code pairs (`3/3`). Its route-plan trace records each unmatched
request as `managed_aggregate fallback=unplanned_route`, proving canonical
error dispatch rather than a synthetic native error response.

This closes only the P3-03 real VJBlog error row. Async rejection, abort,
request-scope escape, and the complete aggregate VM/native gate remain open.

### VJ-RUNTIME-SUPERSET-P3-04 — Immutable default and explicit mutation

- [x] Audit VJ-facing APIs for accidental mutable shared state.
- [x] Define immutable-by-default rules and explicit mutation markers.
- [ ] Expose effect metadata for pure, mutating, blocking, async, unsafe/native,
  and resource-consuming functions.
- [ ] Use effect metadata in semantic diagnostics and JIT admission.
- [ ] Evidence gate: mutation aliasing, concurrent access, blocking call from
  listener, and VM/native diagnostic parity.

### Stage12.118 P3-04 shared middleware continuation state audit - 2026-09-01

- [x] Remove the module-level mutable request continuation flag from the VJ Express server owner.
- Evidence: `stdlib/express/appServer.vj` now keeps `middlewareChainContinue` local to each `runMiddlewareChain` and `runRouteMiddlewareChain` invocation; the dispatch caller uses the existing boolean return instead of reading shared module state. The static negative check found no module-level declaration. `tests/express/testNestedRouterMiddleware.vj` passed from a fresh ReleaseFast VM run and a separately built native executable, covering continue, halt, mounted-router middleware, and error-path behavior. Current-source `zig build test-cpp20-runtime --cache-dir /tmp/vj-runtime-p304-middleware --global-cache-dir /Users/linkworld01/.cache/zig` passed `8008/8008`.
- Root cause: request-local `next()` state was stored in a process-shared mutable cell, so overlapping or nested dispatches could overwrite one another. The state now belongs to the owning call activation; no lock, wrapper, alias, or compatibility path was added.
- Scope: this closes only the P3-04 mutable-shared-state audit child. Immutable-by-default rules, effect metadata, effect-aware diagnostics/JIT admission, and the aggregate P3-04 gate remain open.

### Stage12.119 P3-04 immutable-by-default and explicit mutation markers - 2026-09-01

- [x] Define the current VJ binding and aggregate mutation contract: `let`,
  `const`, and function parameters are immutable; `let mut`/`mut` is the
  explicit mutable-binding marker; `readonly` struct fields remain immutable
  under a mutable root; and immutable roots cannot mutate aggregate members or
  indexes.
- Evidence: [`vj-runtime-immutable-mutation-contract-2026-09-01.md`](../../design/vj-runtime-immutable-mutation-contract-2026-09-01.md),
  `tests/express/testImmutableMutationMarkers.vj`, and
  `scripts/checks/runtime/check_vj_runtime_immutable_mutation_vm_native.sh`.
  The fresh ReleaseFast checker passed the explicit-`mut` positive fixture and
  four negative fixtures (`const`, `let`, immutable aggregate, and
  `readonly` field) in both VM execution and separately built native
  compilation, with the owning immutable/readonly diagnostics asserted in
  both lanes.
- Scope: this closes only the immutable-by-default definition child. Effect
  metadata, effect-aware diagnostics/JIT admission, concurrent/blocking
  acceptance, and the aggregate P3-04 evidence gate remain open.

### Stage12.120 P3-04 function-effect metadata carrier - 2026-09-01

- [x] Expose the six-dimensional function-effect metadata carrier for `pure`,
  `mutating`, `blocking`, `async`, `unsafe/native`, and
  `resource-consuming` behavior from builtin contracts through semantic
  symbols to IR function references.
- Evidence: [`vj-runtime-function-effect-metadata-contract-2026-09-01.md`](../../design/vj-runtime-function-effect-metadata-contract-2026-09-01.md),
  `include/vj/function_effect.hpp`, `tests/integration/test_w15_midend_integration.cpp`,
  and the current-source `test_w15_function_effect_metadata_reaches_ir_function_refs`
  focused test. The test asserts all six bits, conservative `UNKNOWN`, pure
  string-contract classification, and Symbol-to-IR propagation. Current Debug
  VM execution and separately built native execution of
  `tests/express/testCallableNameContract.vj` passed; the full
  `zig build test-cpp20-runtime` suite passed `8010/8010`.
- Scope: this closes only the metadata-carrier child. Effect-aware semantic
  diagnostics, blocking-listener rejection, JIT admission, broader owner
  classification, and the aggregate P3-04 evidence gate remain open.

### Stage12.121 P3-04 async blocking-effect semantic diagnostic - 2026-09-01

- [x] The process contract explicitly marks `_process_wait_for` as
  `BLOCKING | UNSAFE_NATIVE`, and the pre-desugaring async semantic check
  rejects a direct blocking call from an async function while leaving unknown
  effects conservative and unclassified.
- Evidence: `src/semantic/process_builtin_contracts.hpp`,
  `src/semantic/semantic_analyzer.cpp`,
  `tests/misc/testAsyncEffectMetadata.vj`,
  `tests/bugs/testAsyncBlockingCallInvalid.vj`, and
  `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh`.
  The checker passed the async pure-call VM/native positive and asserted the
  same blocking diagnostic from VM and native compilation. Current-source
  `zig build test-cpp20-runtime` passed `7887/7887`.
- Root cause: async/await validation had no consumer for callable effect
  metadata, so a synchronous process wait could enter an event-loop-owned
  async body. The diagnostic now reads the owning `Symbol` contract before
  async desugaring; no name-derived fallback or compatibility path was added.
- Scope: this closes only the async semantic-diagnostic slice. Public-wrapper
  effect propagation, listener-specific admission, JIT admission, concurrent
  access evidence, and the aggregate P3-04 gate remain open.

### Stage12.122 P3-04 effect-aware native-tier admission - 2026-09-01

- [x] Direct local-leaf native-tier admission now requires a known IR function
  reference effect mask equal to `PURE`; unknown, mutating, blocking, async,
  unsafe/native, resource-consuming, and combined masks remain managed.
- Evidence: `src/vm/vm.cpp` consumes `IRValue::function_effects` in both local
  leaf admission and the scalar rejection reason; `tests/unit/test_cpp20_runtime.cpp`
  keeps the pure local-leaf promotion control and adds a blocking/unsafe
  negative that loads the real bytecode module, preserves the managed result,
  reaches `native_promotion_attempted`, and leaves `native_entry == nullptr`.
  With `VJ_VM_NATIVE_TIER_TRACE_FILE` set, the negative emitted the observed
  `rejected` record for `effectAdmissionEntry` at `1000` invocations with
  `reason=function_effect_not_pure`. Current-source
  `zig build test-cpp20-runtime --cache-dir /tmp/vj-runtime-p304-jit-effects-3`
  passed `9925/9925`.
- Root cause: native-tier scalar admission inspected call shape and ABI but
  ignored the semantic effect contract carried by the IR function reference.
  The admission owner now rejects the unsafe effect before native compilation;
  no wrapper, compatibility alias, or alternate execution path was added.
- Scope: this closes only the P3-04 JIT-admission slice. Public-wrapper effect
  propagation, listener-specific blocking admission, concurrent-access
  evidence, broader owner classification, and the aggregate P3-04 gate remain
  open.

### Stage12.123 P3-04 lexical std.path effect classification - 2026-09-01
- [x] Classify lexical path builtins as `PURE` while keeping filesystem-aware resolution builtins `UNKNOWN`.
- Evidence: `src/semantic/path_builtin_contracts.hpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/misc/testPathModule.vj`, `tests/misc/testStdPathResolveWithin.vj`, and `scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh`. The W15 owner test verifies contract-row, `Symbol`, and IR function-reference propagation for `_path_normalize`, plus the conservative unknown row and IR reference for `_path_resolve_symlinks`. The lexical path fixture passed VM and separately built native execution; the filesystem-aware fixture checker passed both VM and native lanes.
- Root cause: every path contract row defaulted to `UNKNOWN`, so semantic and JIT consumers could not distinguish lexical computation from filesystem access. The owner table now declares the classification directly; no name-derived fallback, wrapper, or compatibility path was added.
- Scope: this closes only the lexical `std.path` classification slice. Public-wrapper propagation, listener-specific admission, concurrent access, broader builtin owner classification, and the aggregate P3-04 gate remain open.

### Stage12.124 P3-04 startup trace activation-state audit - 2026-09-01
- [x] Complete the VJBlog startup activation shared-state audit with VM/native runtime parity.
- Evidence: `vjblog/src/api/appBootstrap.vj` captures `startedAtMs` per activation and has no module-level `startupStartedAtMs`; `src/codegen/llvm_backend.cpp` and native fs runtime install the compiled source path before VJ main; `src/runtime/vj_native_json.cpp` classifies native object/array handles before scalar tags; `vjblog/config/app.vj` no longer caches shallow string-bearing `BlogConfig` values in module state. `tests/misc/testNativeJsonDynamicArrayBridge.vj` and `tests/misc/testVjblogPreparationContract.vj` passed in VM and separately built native lanes; `tests/express/testTemplateRenderer.vj` passed native O0/O2; fresh native O2 `migrate.vj` plus `testApiAuthContract.vj` passed the complete auth/session/refresh/revocation/CORS/HTTPS contract; current VM auth passed; `zig build` and the C++20 runtime suite passed `9903/9903`.
- Root causes fixed: startup timing was module-global; native node type checked scalar tags before raw handles; native `fs.scriptDir()` used executable path instead of compiled source; `configForRuntime` retained shallow string-bearing config in shared mutable cache. Each fix is in the owning runtime/compiler/config path; no shim, fallback, alias, or compatibility path was added.
- Scope: this closes only Stage12.124. P3-04 effect-aware semantic diagnostics/JIT admission, public-wrapper propagation, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.125 P3-04 trusted public std.path effect propagation - 2026-09-01
- [x] Propagate the explicit function-effect contract to public `std.path` wrappers without granting metadata to project-local lookalikes.
- Evidence: `src/semantic/path_function_effect_contracts.hpp` owns the canonical `std/path.vj` export contract; `src/semantic/semantic_analyzer.cpp` applies it to named, namespace, and re-exported imported function symbols. The lexical exports carry `PURE`; `resolveWithin` and `resolveSymlinks` remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, filesystem-aware negative, and project-local path negative. `tests/misc/testStdPathEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: public stdlib wrappers had no owner-level effect contract, so imported `std.path` functions stayed `UNKNOWN` even when their canonical private builtin contract was explicit. The semantic import owner now applies a path-and-export contract; it does not infer effects from wrapper bodies or printable/link names.
- Scope: this closes only the trusted public `std.path` propagation slice. Other public stdlib wrappers, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.126 P3-04 trusted public std.string effect propagation - 2026-09-01
- [x] Propagate the explicit function-effect contract to canonical public `std.string` wrappers while keeping unknown exports and lookalike modules conservative.
- Evidence: `src/semantic/string_function_effect_contracts.hpp` owns the canonical `std/string.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to named, namespace, and re-exported imported function symbols. The public local string exports carry `PURE`; unclassified exports and project-local lookalikes remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, unclassified export negative, and project-local module negative. `tests/misc/testStdStringEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: public string wrappers had no canonical owner contract, so imported functions stayed `UNKNOWN` despite their local private builtin contracts being pure. The semantic import owner now applies a path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.126. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.127 P3-04 trusted public std.math effect propagation - 2026-09-01
- [x] Propagate the explicit function-effect contract to canonical public `std.math` deterministic wrappers while keeping random-state operations conservative.
- Evidence: `src/semantic/math_function_effect_contracts.hpp` owns the canonical `std/math.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. Deterministic numeric exports carry `PURE`; `random`, `randomInt`, and `seed` remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, random-state negative, and project-local module negative. `tests/misc/testStdMathEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: public math wrappers had no canonical owner contract, so deterministic imported functions stayed `UNKNOWN` while random-state semantics were not yet safe to classify. The semantic import owner now applies only the canonical path-and-export contract; no name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.127. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.128 P3-04 trusted public std.array observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.array` read-only observations while keeping updates and reordering conservative.
- Evidence: `src/semantic/array_function_effect_contracts.hpp` owns the canonical `std/array.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. `len`, `getAt`, `at`, and `contains` carry `PURE`; creation, update, and reordering exports remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, update negative, and project-local module negative. `tests/misc/testStdArrayEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9894/9894`.
- Root cause: public array wrappers had no canonical owner contract, while update/reordering operations lacked an accepted immutable ownership classification. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.128. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.129 P3-04 trusted public std.bytes value effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.bytes` local value operations while keeping in-place updates conservative.
- Evidence: `src/semantic/bytes_function_effect_contracts.hpp` owns the canonical `std/bytes.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. Local conversions, observations, slicing, concatenation, equality, and encoding exports carry `PURE`; `set` remains `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, update negative, and project-local module negative. `tests/misc/testStdBytesEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all five public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9894/9894`.
- Root cause: public bytes wrappers had no canonical owner contract, while the in-place update operation had no approved aliasing classification. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.129. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.130 P3-04 trusted public std.object observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.object` local observations while keeping creation and in-place updates conservative.
- Evidence: `src/semantic/object_function_effect_contracts.hpp` owns the canonical `std/object.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. `asObject`, `get`, `has`, `keys`, and `keyCount` carry `PURE`; `create`, `set`, and `remove` remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, update negative, and project-local module negative. `tests/misc/testStdObjectEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all five public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9896/9896`.
- Root cause: public object wrappers had no canonical owner contract, while creation and in-place updates had no approved ownership classification. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.130. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.131 P3-04 trusted public std.collections observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.collections` read-only map, set, and vector observations while keeping creation, updates, deletion, clearing, and release conservative.
- Evidence: `src/semantic/collections_function_effect_contracts.hpp` owns the canonical `std/collections.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. Read-only map, set, and vector observations carry `PURE`; creation, updates, deletion, clearing, and release exports remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, update negative, and project-local module negative. `tests/misc/testStdCollectionsEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all six public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9904/9904`.
- Root cause: public collections wrappers had no canonical owner contract, while mutable handle ownership and release semantics were not approved for classification. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.131. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.132 P3-04 trusted public `std.markdown.renderHtml` transformation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.markdown.renderHtml` while retaining conservative UNKNOWN for unclassified and lookalike exports.
- Evidence: `src/semantic/markdown_function_effect_contracts.hpp` owns the canonical `std/markdown.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. `renderHtml` carries `PURE`; unknown exports and project-local lookalikes remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, unclassified export negative, and project-local module negative. `tests/misc/testStdMarkdownEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all seven public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9875/9875`.
- Root cause: the public markdown wrapper had no canonical owner contract, so the deterministic renderer remained `UNKNOWN` at import boundaries. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.132. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.133 P3-04 trusted public std.re observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.re` existing-handle matching and local text transformations while keeping handle lifecycle operations conservative.
- Evidence: `src/semantic/re_function_effect_contracts.hpp` owns the canonical `std/re.vj` export contract, and `src/semantic/semantic_analyzer.cpp` applies it to imported function symbols. Matching, finding, replacement, and splitting exports carry `PURE`; `compile`, `create`, `free`, and `isMatch` remain `UNKNOWN`. `tests/integration/test_w15_midend_integration.cpp` passed the namespace/named symbol checks, IR-reference propagation, handle-creation negative, unclassified export negative, and project-local module negative. `tests/misc/testStdReEffectPropagation.vj` passed in VM and in a separately built native O2 executable; with all eight public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9915/9915`.
- Root cause: the public regex wrapper had no canonical owner contract, while handle lifecycle operations are backed by runtime-owned state. The semantic import owner now applies only the canonical path-and-export contract; no wrapper-body inference, name-only inference, shim, fallback, or alias was added.
- Scope: this closes only Stage12.133. Remaining public stdlib owner contracts, effect-aware listener admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.134 P3-04 trusted public std.process blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.process.waitFor`, keep process observations conservative, and reject the public blocking member call from an async function before lowering.
- Evidence: `src/semantic/process_function_effect_contracts.hpp` owns the canonical `std/process.vj` export contract; `src/semantic/semantic_analyzer.cpp` canonicalizes the configured stdlib root, uses the true exported name for namespace and named imports, collects imported symbols before async-effect validation, and preserves the metadata through IR function references. `tests/integration/test_w15_midend_integration.cpp` passed the public process symbol, IR, unknown-export, and lookalike checks; the relevant public wrapper tests passed in the W15 run (158 assertions passed, with three unrelated pre-existing W15 fixture failures). `tests/misc/testStdProcessEffectPropagation.vj` passed VM and separately built native O2. `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh` passed VM/native pure and public-observation positives plus direct-private and public-member blocking negatives. Current-source `zig build test-cpp20-runtime --cache-dir /tmp/vj-runtime-p304-process-final` passed `9862/9862`.
- Root cause: imported public effects were assigned after the pre-desugaring async check, and trusted owner lookup compared relative configured roots against canonical module paths while named aliases exposed local rather than exported names. The owning semantic import and phase-order paths now resolve these identities directly; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.134. Listener-specific blocking admission, concurrent-access evidence, remaining public owner contracts, and the aggregate P3-04 gate remain open.

### Stage12.135 P3-04 request-local transport policy concurrent access - 2026-09-01
- [x] Remove the VJBlog module-global transport-policy cache and prove concurrent request isolation through real VM/native listeners.
- Evidence: `vjblog/src/api/transport.vj` now builds a request-local immutable `TransportPolicy`; `scripts/checks/product/vjblog/check_vjblog_request_scope_http.sh` rejects `cachedTransport*` globals and passed 16 overlapping `GET /api/posts` requests in both the VM listener and separately built native listener. Every response preserved the expected collection shape, its own `X-Request-ID`, and `Cache-Control: no-store, max-age=0, must-revalidate`. The current C++20 runtime wrapper suite passed `9905/9905`.
- Root cause: the generation-based four-cell module cache was a shared multi-field refresh boundary, not a request-owned atomic snapshot. The transport guard now reads environment values into one local policy per request; no lock workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.135. Listener-specific blocking admission, remaining public owner contracts, and the aggregate P3-04 gate remain open.

### Stage12.136 P3-04 synchronous listener blocking-effect admission - 2026-09-01
- [x] Reject a known `BLOCKING` call from a trusted Express synchronous or native listener handler before either listener can execute it.
- Evidence: `scripts/checks/runtime/check_vj_runtime_http_blocking_listener_vm_native.sh` passed the ordinary route positive through the VM and a separately built native executable, and rejected the blocking route with the same diagnostic in both VM and native compiler lanes.
- Root cause: trusted route registration now resolves the canonical Express owner and checks the registered local handler or inline lambda against the existing `Symbol::function_effects` carrier; no function-name inference, second effect table, compatibility shim, or runtime fallback was added.
- Scope: closes only Stage12.136. Unknown/transitive callable effects, remaining owner contracts, and the aggregate P3-04 gate remain open.

### Stage12.137 P3-04 trusted public std.time blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING` metadata to canonical public `std.time.sleep` while keeping other time exports and project-local lookalikes conservative.
- Evidence: `src/semantic/time_builtin_contracts.hpp` owns the private `_time_sleep` contract and `src/semantic/time_function_effect_contracts.hpp` owns the canonical `std/time.vj` export contract. The W15 midend test passed the private row, public symbol, IR-reference, unknown-export, and lookalike-module assertions. `tests/misc/testStdTimeEffectPropagation.vj` passed in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicTimeBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh`.
- Root cause: the synchronous `_time_sleep` builtin and its public wrapper had no effect owner, so a real sleep remained `UNKNOWN` to semantic consumers. The owning contract path now shares the explicit `BLOCKING` metadata through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.137. Remaining public owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.138 P3-04 trusted public std.net.httpGet blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.net.httpGet` while keeping Result-based and other network exports conservative.
- Evidence: `src/semantic/net_mw_builtin_contracts.hpp` owns the private `_net_http_get` effect row and `src/semantic/net_function_effect_contracts.hpp` owns the canonical `std/net.vj` export contract. The W15 midend test passed the private row, public symbol, IR-reference, unknown-export, and lookalike-module assertions. `tests/misc/testStdNetHttpGetEffectPropagation.vj` passed against a real local HTTP server in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicNetHttpGetBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_net_http_get_effect_vm_native.sh`.
- Root cause: synchronous `_net_http_get` and public `std.net.httpGet` had no effect owner, so a real network wait stayed `UNKNOWN` to semantic consumers. The owning net contract now shares one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.138. Remaining public owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.139 P3-04 trusted public std.fs.exists blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.exists` while keeping other filesystem exports and project-local lookalikes conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_exists` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` export contract. The W15 midend test passed the private row, public symbol, IR-reference, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsExistsEffectPropagation.vj` passed against the real repository filesystem in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsExistsBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_exists_effect_vm_native.sh`.
- Root cause: synchronous `_fs_exists` and public `std.fs.exists` had no effect owner, so a host filesystem wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.139. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.140 P3-04 trusted public std.fs.existsResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.existsResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_exists_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `existsResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsExistsResultEffectPropagation.vj` passed a real repository filesystem `Result::Ok` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsExistsResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_exists_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_exists_checked` and public `std.fs.existsResult` had no effect owner, so the checked host filesystem wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.140. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.141 P3-04 trusted public std.fs.read blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.read` while keeping checked read, mutation, and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_file` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `read` export contract. The W15 midend test passed the private row, public symbol, IR-reference, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsReadEffectPropagation.vj` read the real repository `std/fs.vj` file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_effect_vm_native.sh`.
- Root cause: synchronous `_fs_read_file` and public `std.fs.read` had no effect owner, so a host file read stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.141. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.142 P3-04 trusted public std.fs.write mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.write` while keeping checked write, append, and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_write_file` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `write` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsWriteEffectPropagation.vj` wrote and read back a real temporary filesystem file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsWriteBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_write_effect_vm_native.sh`.
- Root cause: synchronous `_fs_write_file` and public `std.fs.write` had no effect owner, so host filesystem mutation and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.142. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.143 P3-04 trusted public std.fs.append mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.append` while keeping checked append, write Result, and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_append_file` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `append` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsAppendEffectPropagation.vj` wrote, appended, and read back a real temporary filesystem file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsAppendBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_append_effect_vm_native.sh`.
- Root cause: synchronous `_fs_append_file` and public `std.fs.append` had no effect owner, so host filesystem mutation and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.143. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.144 P3-04 trusted public std.fs.appendResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.appendResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_append_file_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `appendResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all three effect dimensions, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsAppendResultEffectPropagation.vj` passed a real temporary-file `Result::Ok(true)` and readback in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsAppendResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_append_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_append_file_checked` and public `std.fs.appendResult` had no effect owner, so checked host filesystem mutation and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.144. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.145 P3-04 trusted public std.fs.open resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.open` while keeping `openResult`, `openDir`, and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_open` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `open` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all four effect dimensions, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsOpenEffectPropagation.vj` acquired, checked, closed, and removed a real temporary filesystem handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsOpenBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_open_effect_vm_native.sh`.
- Root cause: synchronous `_fs_open` and public `std.fs.open` had no effect owner, so host handle acquisition, mode-dependent mutation, and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.145. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.146 P3-04 trusted public std.fs.openResult resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openResult` while keeping `openDir`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_open_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `openResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all four effect dimensions, unknown-export, and lookalike-module assertions. `tests/misc/testStdFsOpenResultEffectPropagation.vj` acquired, checked, closed, and removed a real temporary filesystem handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsOpenResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_open_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_open_checked` and public `std.fs.openResult` had no effect owner, so checked host handle acquisition, mode-dependent mutation, and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.146. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.147 P3-04 trusted public std.fs.openDir resource/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openDir` while keeping `openDirResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_open_dir` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `openDir` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsOpenDirEffectPropagation.vj` acquired, identified, closed, and removed a real temporary directory handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsOpenDirBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_open_dir_effect_vm_native.sh`.
- Root cause: synchronous `_fs_open_dir` and public `std.fs.openDir` had no effect owner, so directory handle acquisition and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.147. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.148 P3-04 trusted public std.fs.openDirResult resource/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openDirResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_open_dir_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `openDirResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsOpenDirResultEffectPropagation.vj` acquired, identified, closed, and removed a real temporary directory handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsOpenDirResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_open_dir_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_open_dir_checked` and public `std.fs.openDirResult` had no effect owner, so checked directory handle acquisition and its wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.148. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.149 P3-04 trusted public std.fs.close resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.close` while keeping `closeResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_close_handle` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `close` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all four effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsCloseEffectPropagation.vj` opened, closed, observed the closed state, and removed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsCloseBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_close_effect_vm_native.sh`.
- Root cause: synchronous `_fs_close_handle` and public `std.fs.close` had no effect owner, so handle state mutation, native release, and their wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.149. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.150 P3-04 trusted public std.fs.closeResult resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.closeResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_close_handle_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `closeResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsCloseResultEffectPropagation.vj` opened, observed a `Result::Ok(true)` close and the closed state, and removed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsCloseResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_close_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_close_handle_checked` and public `std.fs.closeResult` had no effect owner, so checked handle state mutation, native release, and their wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit resource/mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.150. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.151 P3-04 trusted public std.fs.readChunk blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChunk` while keeping `readChunkResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_chunk` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `readChunk` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsReadChunkEffectPropagation.vj` wrote, flushed, reopened, and read a real temporary file through a handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadChunkBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_chunk_effect_vm_native.sh`.
- Root cause: synchronous `_fs_read_chunk` and public `std.fs.readChunk` had no effect owner, so host file reads and their wait stayed `UNKNOWN` to semantic consumers. The owning contract path now shares one explicit blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.151. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.152 P3-04 trusted public std.fs.readChunkResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChunkResult` while keeping `writeChunk`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_chunk_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `readChunkResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsReadChunkResultEffectPropagation.vj` wrote, flushed, reopened, and read a real temporary file through a checked Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadChunkResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_chunk_result_effect_vm_native.sh`.
- Root cause: the checked `_fs_read_chunk_checked` transport and public `std.fs.readChunkResult` export were absent, so checked host file reads and their wait could not reach semantic consumers. The owning runtime, ABI, builtin-registration, trusted-import, and IR paths now carry one explicit blocking/native mask; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.152. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.153 P3-04 trusted public std.fs.writeChunk mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChunk` while keeping `writeChunkResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_write_chunk` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `writeChunk` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsWriteChunkEffectPropagation.vj` wrote, flushed, closed, and read back a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsWriteChunkBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_write_chunk_effect_vm_native.sh`.
- Root cause: synchronous `_fs_write_chunk` and public `std.fs.writeChunk` had no owner-level effect contract, so file-handle mutation, host blocking, and native crossing stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mutation/blocking/native mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.153. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.154 P3-04 trusted public std.fs.writeChunkResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChunkResult` while keeping `flush`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_write_chunk_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `writeChunkResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsWriteChunkResultEffectPropagation.vj` wrote, flushed, closed, and read back a real temporary file through a checked Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsWriteChunkResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_write_chunk_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_write_chunk_checked` and public `std.fs.writeChunkResult` had no owner-level mutation/blocking/native effect contract, so checked file-handle mutation and host wait stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.154. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.155 P3-04 trusted public std.fs.flush mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.flush` while keeping `flushResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_flush_handle` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `flush` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsFlushEffectPropagation.vj` wrote, flushed, closed, and read back a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsFlushBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_flush_effect_vm_native.sh`.
- Root cause: synchronous `_fs_flush_handle` and public `std.fs.flush` had no owner-level mutation/blocking/native effect contract, so buffered external-state mutation and host wait stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.155. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.156 P3-04 trusted public std.fs.flushResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.flushResult` while keeping `seek`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_flush_handle_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `flushResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsFlushResultEffectPropagation.vj` wrote, flushed through a checked `Result::Ok(true)`, closed, and read back a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsFlushResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_flush_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_flush_handle_checked` and public `std.fs.flushResult` had no owner-level mutation/blocking/native effect contract, so checked buffered-state mutation and host wait stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.156. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.157 P3-04 trusted public std.fs.seek mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.seek` while keeping `seekResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_seek` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `seek` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsSeekEffectPropagation.vj` wrote, sought to the start, and read back a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsSeekBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_seek_effect_vm_native.sh`.
- Root cause: synchronous `_fs_seek` and public `std.fs.seek` had no owner-level mutation/blocking/native effect contract, so file-position mutation and host wait stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.157. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.158 P3-04 trusted public std.fs.seekResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.seekResult` while keeping `tell`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_seek_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `seekResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsSeekResultEffectPropagation.vj` wrote, sought through a checked Result, and read back a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsSeekResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_seek_result_effect_vm_native.sh`.
- Root cause: public `std.fs.seekResult` had no owner-level mutation/blocking/native effect contract, so checked file-position mutation and host wait stayed `UNKNOWN` to semantic consumers. The existing checked builtin contract and trusted import path now carry one explicit mask through semantic and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.158. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.159 P3-04 trusted public std.fs.tell blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tell` while keeping `tellResult`, `eof`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_tell` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tell` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsTellEffectPropagation.vj` wrote, sought to the start, observed the offset, and closed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTellBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_tell_effect_vm_native.sh`.
- Root cause: synchronous `_fs_tell` and public `std.fs.tell` had no owner-level blocking/native effect contract, so host offset observation stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.159. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.160 P3-04 trusted public std.fs.tellResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tellResult` while keeping `eof`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_tell_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tellResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTellResultEffectPropagation.vj` wrote, sought to the start, observed the offset through a checked Result, and closed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTellResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_tell_result_effect_vm_native.sh`.
- Root cause: public `std.fs.tellResult` had no owner-level blocking/native effect contract, so checked host offset observation stayed `UNKNOWN` to semantic consumers. The existing checked builtin registration and trusted import path now carry one explicit mask through semantic and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.160. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.161 P3-04 trusted public std.fs.eof blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.eof` while keeping `eofResult`, other filesystem Result, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_eof` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `eof` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown Result export, and lookalike-module assertions. `tests/misc/testStdFsEofEffectPropagation.vj` wrote, sought, read to EOF, and observed the host EOF state on a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsEofBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_eof_effect_vm_native.sh`.
- Root cause: synchronous `_fs_eof` and public `std.fs.eof` had no owner-level blocking/native effect contract, so host EOF observation stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit mask through builtin registration, trusted import binding, and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.161. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.162 P3-04 trusted public std.fs.eofResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.eofResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_eof_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `eofResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsEofResultEffectPropagation.vj` wrote, sought, observed EOF through a checked Result, and closed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsEofResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_eof_result_effect_vm_native.sh`.
- Root cause: public `std.fs.eofResult` had no owner-level blocking/native effect contract, so checked host EOF observation stayed `UNKNOWN` to semantic consumers. The existing checked builtin registration and trusted import path now carry one explicit mask through semantic and IR references; no name inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.162. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.163 P3-04 trusted public std.fs.isOpenResult blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isOpenResult` while keeping `isFileHandleResult`, other handle-kind, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_is_open_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isOpenResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsOpenResultEffectPropagation.vj` observed live and closed states for a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsOpenResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_open_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_open_checked` and public `std.fs.isOpenResult` had no owner-level registry-observation contract, so mutex-serialized native handle-state observation stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit blocking/native mask through builtin registration, trusted import binding, and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.163. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.164 P3-04 trusted public std.fs.isFileHandleResult blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isFileHandleResult` while keeping `isDirHandleResult`, other handle-kind, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_is_file_handle_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isFileHandleResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsFileHandleResultEffectPropagation.vj` observed a real file handle as a file, including after close, in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsFileHandleResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_file_handle_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_file_handle_checked` and public `std.fs.isFileHandleResult` had no owner-level registry-observation contract, so mutex-serialized native handle-kind observation stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit blocking/native mask through builtin registration, trusted import binding, and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.164. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.165 P3-04 trusted public std.fs.isDirHandleResult blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isDirHandleResult` while keeping legacy `isOpen`, other handle-kind, and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_is_dir_handle_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isDirHandleResult` export contract. The W15 midend test passed the checked builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsDirHandleResultEffectPropagation.vj` observed a real directory handle as a directory, including after close, in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsDirHandleResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_dir_handle_result_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_dir_handle_checked` and public `std.fs.isDirHandleResult` had no owner-level registry-observation contract, so mutex-serialized native handle-kind observation stayed `UNKNOWN` to semantic consumers. The owning contract path now carries one explicit blocking/native mask through builtin registration, trusted import binding, and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.165. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.166 P3-04 trusted public std.fs.isOpen blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isOpen` while keeping `isFileHandle`, other handle-kind, and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isOpen` export contract, while the existing `_fs_is_open` builtin row remains the private owner contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsOpenEffectPropagation.vj` observed live and closed state for a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsOpenBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_open_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_open` and public `std.fs.isOpen` had a private builtin effect row but no canonical public export binding, so mutex-serialized native handle-state observation stayed `UNKNOWN` after the trusted import boundary. The existing owner row is now propagated directly to the canonical export and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.166. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.167 P3-04 trusted public std.fs.isFileHandle blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isFileHandle` while keeping `isDirHandle`, other handle-kind, and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isFileHandle` export contract, while the existing `_fs_is_file_handle` builtin row remains the private owner contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsFileHandleEffectPropagation.vj` observed live and closed file-handle kind for a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsFileHandleBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_file_handle_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_file_handle` and public `std.fs.isFileHandle` had a private builtin effect row but no canonical public export binding, so mutex-serialized native handle-kind observation stayed `UNKNOWN` after the trusted import boundary. The existing owner row is now propagated directly to the canonical export and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.167. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.168 P3-04 trusted public std.fs.isDirHandle blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isDirHandle` while keeping other handle-kind and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `isDirHandle` export contract, while the existing `_fs_is_dir_handle` builtin row remains the private owner contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsIsDirHandleEffectPropagation.vj` observed live and closed directory-handle kind for a real temporary directory in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsIsDirHandleBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_is_dir_handle_effect_vm_native.sh`.
- Root cause: synchronous `_fs_is_dir_handle` and public `std.fs.isDirHandle` had a private builtin effect row but no canonical public export binding, so mutex-serialized native handle-kind observation stayed `UNKNOWN` after the trusted import boundary. The existing owner row is now propagated directly to the canonical export and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.168. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.169 P3-04 trusted public std.fs.readDirNext blocking/native-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readDirNext` while keeping other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_dir_next` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `readDirNext` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsReadDirNextEffectPropagation.vj` created and observed a real directory entry through a live directory handle in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadDirNextBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_dir_next_effect_vm_native.sh`.
- Root cause: synchronous `_fs_read_dir_next` and public `std.fs.readDirNext` had no owner-level effect contract, so mutex-serialized native directory-stream observation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.169. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.170 P3-04 trusted public std.fs.delete mutating/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.delete` while keeping other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_remove` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `delete` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsDeleteEffectPropagation.vj` created and removed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsDeleteMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_delete_effect_vm_native.sh`.
- Root cause: synchronous `_fs_remove` and public `std.fs.delete` had no owner-level effect contract, so the host filesystem mutation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no resource-consumption inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.170. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.171 P3-04 trusted public std.fs.listDir blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDir` while keeping other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_dir` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `listDir` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsListDirEffectPropagation.vj` created and observed two real directory entries in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsListDirBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_list_dir_effect_vm_native.sh`.
- Root cause: synchronous `_fs_read_dir` and public `std.fs.listDir` had no owner-level effect contract, so host directory listing stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.171. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.172 P3-04 trusted public std.fs.mkdir mutating/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdir` while keeping other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_mkdir` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `mkdir` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsMkdirEffectPropagation.vj` created a real child directory under a temporary parent in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsMkdirMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_mkdir_effect_vm_native.sh`.
- Root cause: synchronous `_fs_mkdir` and public `std.fs.mkdir` had no owner-level effect contract, so the host directory mutation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no resource-consumption inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.172. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.173 P3-04 trusted public std.fs.mkdirAll mutating/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAll` while keeping other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_mkdir_all` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `mkdirAll` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsMkdirAllEffectPropagation.vj` created a real nested directory tree in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsMkdirAllMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_mkdir_all_effect_vm_native.sh`.
- Root cause: synchronous `_fs_mkdir_all` and public `std.fs.mkdirAll` had no owner-level effect contract, so the host recursive directory mutation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no resource-consumption inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.173. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.174 P3-04 trusted public std.fs.permissions blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissions` while keeping `setPermissions`, checked/Result permission exports, and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_permissions` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `permissions` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsPermissionsEffectPropagation.vj` observed permissions on a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsPermissionsBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_permissions_effect_vm_native.sh`.
- Root cause: synchronous `_fs_permissions` and public `std.fs.permissions` had no owner-level effect contract, so host permission observation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation or resource-consumption inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.174. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.175 P3-04 trusted public std.fs.setPermissions mutating/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissions` while keeping checked/Result permission exports and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_set_permissions` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `setPermissions` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsSetPermissionsEffectPropagation.vj` changed and re-read permission bits on a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsSetPermissionsMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_set_permissions_effect_vm_native.sh`.
- Root cause: synchronous `_fs_set_permissions` and public `std.fs.setPermissions` had no owner-level effect contract, so the host permission mutation stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no resource-consumption inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.175. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.176 P3-04 trusted public std.fs.tempFile resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFile` while keeping `tempDir`, `tempPath`, checked/Result temporary-resource exports, and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_temp_file` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempFile` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempFileEffectPropagation.vj` created, observed, and removed a real caller-owned temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempFileResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_file_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_file` and public `std.fs.tempFile` had no owner-level effect contract, so host temporary-file creation, blocking allocation, native crossing, and caller-owned resource consumption stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no workaround, compatibility shim, fallback, alias, or inference was added.
- Scope: closes only Stage12.176. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.177 P3-04 trusted public std.fs.tempDir resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDir` while keeping `tempPath`, checked/Result temporary-resource exports, and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_temp_dir` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempDir` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempDirEffectPropagation.vj` created, observed, and removed a real caller-owned temporary directory in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempDirResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_dir_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_dir` and public `std.fs.tempDir` had no owner-level effect contract, so host temporary-directory creation, blocking allocation, native crossing, and caller-owned resource consumption stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no workaround, compatibility shim, fallback, alias, or inference was added.
- Scope: closes only Stage12.177. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.178 P3-04 trusted public std.fs.tempPath blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tempPath` while keeping `MUTATING` and `RESOURCE_CONSUMING` clear, and keeping checked/Result temporary-resource exports and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_temp_path` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempPath` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempPathEffectPropagation.vj` resolved and validated the real host temporary directory in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempPathBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_path_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_path` and public `std.fs.tempPath` had no owner-level effect contract, so host temporary-directory lookup stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation/resource inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.178. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.179 P3-04 trusted public std.fs.readChecked blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChecked` while keeping mutation/resource-consumption clear, `readResult`, and other filesystem and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_read_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `readChecked` export contract. The W15 midend test passed the builtin row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsReadCheckedEffectPropagation.vj` wrote and read real file contents in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_read_checked` and public `std.fs.readChecked` had no owner-level effect contract, so checked host file I/O stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation/resource inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.179. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.180 P3-04 trusted public std.fs.readResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readResult` while keeping mutation/resource-consumption clear, and keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `readResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_read_checked` blocking/native row. The W15 midend test passed the public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsReadResultEffectPropagation.vj` wrote and read real file contents through a Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsReadResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_read_result_effect_vm_native.sh`.
- Root cause: public `std.fs.readResult` had no owner-level public export contract, so checked host file I/O stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_read_checked` owner row is now propagated directly to the canonical Result export and IR references; no mutation/resource inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.180. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.181 P3-04 trusted public std.fs.writeChecked mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChecked` while keeping `writeResult`, append, and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_write_checked` effect row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `writeChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsWriteCheckedEffectPropagation.vj` wrote and read back real temporary-file contents in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsWriteCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_write_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_write_checked` and public `std.fs.writeChecked` had no owner-level effect contract, so host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.181. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.182 P3-04 trusted public std.fs.writeResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeResult` while keeping other filesystem Result and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `writeResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_write_checked` mutation/blocking/native row. The W15 midend test passed the public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsWriteResultEffectPropagation.vj` wrote and read back real file contents through a Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsWriteResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_write_result_effect_vm_native.sh`.
- Root cause: public `std.fs.writeResult` had no owner-level public export contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_write_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.182. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.183 P3-04 trusted public std.fs.listDirChecked blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDirChecked` while keeping mutation/resource-consumption clear and other directory-listing Result and legacy exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_list_dir_checked` blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `listDirChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsListDirCheckedEffectPropagation.vj` created real directory entries and listed them in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsListDirCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_list_dir_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_list_dir_checked` and public `std.fs.listDirChecked` had no owner-level effect contract, so checked host directory I/O stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no mutation/resource inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.183. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.184 P3-04 trusted public std.fs.listDirResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDirResult` while keeping mutation/resource-consumption clear and other directory-listing and legacy exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `listDirResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_list_dir_checked` blocking/native row. The W15 midend test passed the public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsListDirResultEffectPropagation.vj` created real directory entries and observed them through a Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsListDirResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_list_dir_result_effect_vm_native.sh`.
- Root cause: public `std.fs.listDirResult` had no owner-level public export contract, so checked host directory I/O stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_list_dir_checked` owner row is now propagated directly to the canonical Result export and IR references; no mutation/resource inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.184. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.185 P3-04 trusted public std.fs.mkdirAllChecked mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAllChecked` while keeping Result and other directory-creation exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_mkdir_all_checked` mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `mkdirAllChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsMkdirAllCheckedEffectPropagation.vj` created and removed a real nested directory tree in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsMkdirAllCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_mkdir_all_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_mkdir_all_checked` and public `std.fs.mkdirAllChecked` had no owner-level effect contract, so checked host directory mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.185. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.186 P3-04 trusted public std.fs.mkdirAllResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAllResult` while keeping other directory-creation and filesystem Result exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `mkdirAllResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_mkdir_all_checked` mutation/blocking/native row. The W15 midend test passed the public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsMkdirAllResultEffectPropagation.vj` created and removed a real nested directory tree through a Result in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsMkdirAllResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_mkdir_all_result_effect_vm_native.sh`.
- Root cause: public `std.fs.mkdirAllResult` had no owner-level public export contract, so checked host directory mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_mkdir_all_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.186. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.187 P3-04 trusted public std.fs.deleteChecked mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.deleteChecked` while keeping `deleteResult` and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the private `_fs_delete_checked` mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `deleteChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsDeleteCheckedEffectPropagation.vj` created and removed a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsDeleteCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_delete_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_delete_checked` and public `std.fs.deleteChecked` had no owner-level effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.187. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.188 P3-04 trusted public std.fs.deleteResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.deleteResult` while keeping other filesystem Result exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `deleteResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_delete_checked` mutation/blocking/native row. The W15 midend test passed the public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsDeleteResultEffectPropagation.vj` deleted a real temporary file through a `Result` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsDeleteResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_delete_result_effect_vm_native.sh`.
- Root cause: public `std.fs.deleteResult` had no owner-level public export contract, so the checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_delete_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.188. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.189 P3-04 trusted public std.fs.permissionsChecked blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissionsChecked` while keeping `permissionsResult` and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_permissions_checked` blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `permissionsChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsPermissionsCheckedEffectPropagation.vj` observed permissions on a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsPermissionsCheckedBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_permissions_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_permissions_checked` and public `std.fs.permissionsChecked` had no owner-level effect contract, so checked host filesystem observation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.189. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.190 P3-04 trusted public std.fs.permissionsResult blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissionsResult` while keeping other filesystem Result exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_permissions_checked` blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `permissionsResult` export contract. The W15 midend test passed the public symbol, IR-reference, both effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsPermissionsResultEffectPropagation.vj` observed permissions on a real temporary file through a `Result` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsPermissionsResultBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_permissions_result_effect_vm_native.sh`.
- Root cause: public `std.fs.permissionsResult` had no owner-level public effect contract, so checked host filesystem observation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_permissions_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.190. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.191 P3-04 trusted public std.fs.setPermissionsChecked mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissionsChecked` while keeping `setPermissionsResult` and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_set_permissions_checked` mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `setPermissionsChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsSetPermissionsCheckedEffectPropagation.vj` changed and observed permissions on a real temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsSetPermissionsCheckedMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_set_permissions_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_set_permissions_checked` and public `std.fs.setPermissionsChecked` had no owner-level effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.191. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.192 P3-04 trusted public std.fs.setPermissionsResult mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissionsResult` while keeping other filesystem Result exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_set_permissions_checked` mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `setPermissionsResult` export contract. The W15 midend test passed the public symbol, IR-reference, all three effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsSetPermissionsResultEffectPropagation.vj` changed and observed permissions on a real temporary file through a `Result` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsSetPermissionsResultMutatingBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_set_permissions_result_effect_vm_native.sh`.
- Root cause: public `std.fs.setPermissionsResult` had no owner-level public effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_set_permissions_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.192. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.193 P3-04 trusted public std.fs.tempFileChecked resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFileChecked` while keeping `tempFileResult` and other filesystem exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_temp_file_checked` resource/mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempFileChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempFileCheckedEffectPropagation.vj` created and removed a real caller-owned temporary file in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempFileCheckedResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_file_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_file_checked` and public `std.fs.tempFileChecked` had no owner-level effect contract, so external resource acquisition, host mutation, and the wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.193. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.194 P3-04 trusted public std.fs.tempFileResult resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFileResult` while keeping other filesystem Result exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempFileResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_temp_file_checked` resource/mutation/blocking/native row. The W15 midend test passed the public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempFileResultEffectPropagation.vj` created and removed a real caller-owned temporary file through a `Result` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempFileResultResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_file_result_effect_vm_native.sh`.
- Root cause: public `std.fs.tempFileResult` had no owner-level public export contract, so external resource acquisition, host mutation, and the wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_temp_file_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.194. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.195 P3-04 trusted public std.fs.tempDirChecked resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDirChecked` while keeping other filesystem directory Result exports conservative.
- Evidence: `src/semantic/fs_builtin_contracts.hpp` owns the checked `_fs_temp_dir_checked` resource/mutation/blocking/native row and `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempDirChecked` export contract. The W15 midend test passed the private row, public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempDirCheckedEffectPropagation.vj` created and removed a real caller-owned temporary directory in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempDirCheckedResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_dir_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_dir_checked` and public `std.fs.tempDirChecked` had no owner-level effect contract, so external resource acquisition, host mutation, and the wait stayed `UNKNOWN` after the trusted import boundary. The owner row is now propagated directly to the canonical export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.195. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.196 P3-04 trusted public std.fs.tempDirResult resource/mutation/blocking-effect propagation - 2026-09-01

- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDirResult` while keeping other filesystem Result exports conservative.
- Evidence: `src/semantic/fs_function_effect_contracts.hpp` owns the canonical `std/fs.vj` `tempDirResult` export contract, while `src/semantic/fs_builtin_contracts.hpp` already owns the checked `_fs_temp_dir_checked` resource/mutation/blocking/native row. The W15 midend test passed the public symbol, IR-reference, all four effect dimensions, unknown export, and lookalike-module assertions. `tests/misc/testStdFsTempDirResultEffectPropagation.vj` created and removed a real caller-owned temporary directory through a `Result` in VM and a separately built native O2 executable. `tests/bugs/testAsyncPublicFsTempDirResultResourceBlockingCallInvalid.vj` was rejected with the same blocking diagnostic in VM and native compiler lanes through `scripts/checks/runtime/check_vj_std_fs_temp_dir_result_effect_vm_native.sh`.
- Root cause: public `std.fs.tempDirResult` had no owner-level public export contract, so external resource acquisition, host mutation, and the wait stayed `UNKNOWN` after the trusted import boundary. The existing `_fs_temp_dir_checked` owner row is now propagated directly to the canonical Result export and IR references; no inference, workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.196. Remaining filesystem/network/process/time owner contracts, unknown/transitive callable effects, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.197 P3-05 task lifecycle enum state contract - 2026-09-01

- [x] Use the closed public `TaskState` enum for task lifecycle observation:
  `Pending`, `Running`, `Ready`, `Failed`, `Cancelled`, and `Invalid`, with
  declaration-order discriminants `0` through `5`.
- Evidence: `docs/design/vj-runtime-task-state-enum-contract-2026-09-01.md`,
  `tests/misc/testTaskTypedState.vj`, and
  `tests/bugs/testTaskStateStringAssignmentInvalid.vj` passed through
  `scripts/checks/runtime/check_vj_task_typed_state_vm_native.sh`. The checker
  exercised the default installed semantic pack in VM and a separately built
  native O2 executable, and rejected typed-state-to-string assignment in both
  compiler lanes. W15 passed the new semantic/IR contract test with `143 total,
  280 passed, 3 known baseline failures`; the full runtime suite passed
  `10152/10152`; the fresh build passed `63/63` steps.
- Root cause: the semantic builtin/native task-state boundary exposed a string
  and the semantic-pack loader synthesized imported enums without their
  variants. The owning paths now use a stable integer ABI, persist enum variant
  AST declarations in semantic-pack version 4, retain imported enum metadata,
  and compare enum values by type/discriminant/payload in VM and native LLVM
  lowering. No workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only the task-lifecycle slice of P3-05. HTTP lifecycle,
  compiler states, startup restore states, workflow outcomes, general
  exhaustive-handling policy, and persisted state-version compatibility remain
  open.

### Stage12.198 P3-05 HTTP response lifecycle enum state contract - 2026-09-01

- [x] Use the closed public `HttpResponseState` enum for server response
  lifecycle observation: `Ready`, `Committing`, `Committed`, `Cancelled`,
  `Failed`, and `Invalid`, with declaration-order discriminants `0` through
  `5`.
- Evidence: `docs/design/vj-runtime-http-response-state-enum-contract-2026-09-01.md`,
  positive/negative VJ fixtures, and
  `scripts/checks/runtime/check_vj_net_http_response_state_vm_native.sh` passed
  unknown, failed-validation, reset, committed, and duplicate-commit rows in
  VM and a separately built native O2 executable, and rejected typed-state to
  string assignment in both compiler lanes. W15 passed the imported enum and
  return-type contract within `144 total, 282 passed, 3 known baseline
  failures`; the full C++20 runtime suite passed `10065/10065`; the fresh build
  passed `63/63` steps.
- Root cause: VM and native HTTP response owners stored only a boolean sent
  flag, while the native owner-local sink already had a typed lifecycle. The
  connection response owners now store the shared `VjHttpResponseState`, the
  private ABI returns its stable discriminant, and failed validation/transport
  commits remain observable as `Failed`; no workaround, compatibility shim,
  fallback, or alias was added.
- Scope: closes only the HTTP-lifecycle slice of P3-05. Compiler states,
  startup restore states, workflow outcomes, general exhaustive-handling
  policy, and persisted state-version compatibility remain open.

### Stage12.199 P3-05 compiler worker state enum contract - 2026-09-01

- [x] Use the closed public C++20 `VjCompilerWorkerState` enum for the
  incremental compiler worker pool: `Idle=0`, `Running=1`, and `Invalid=2`;
  declaration order is the stable ABI discriminant contract.
- Evidence: `docs/design/vj-runtime-compiler-worker-state-enum-contract-2026-09-01.md`,
  `tests/compiler/test_compiler_worker.cpp`, and
  `scripts/checks/runtime/check_vj_compiler_worker_state_vm_native.sh` passed
  the real worker `Idle -> Running -> Idle` transition, null-handle negative,
  and VM/native source positive/negative lanes. `zig build test-compiler-worker`
  passed `5/5`; C++20 semantic smoke passed `136/136`; fresh build passed
  `63/63` steps.
- Root cause: the compiler worker exposed only final artifact status while its
  pool lifecycle was implicit in queue and active-job counters. The owning
  worker API now derives one mutex-consistent state directly from those
  counters; the C++ view preserves the same discriminants and destroyed
  handles are not queryable. No workaround, compatibility shim, fallback, or
  alias was added.
- Scope: closes only the compiler-worker state slice of P3-05. Startup restore
  states, workflow outcomes, exhaustive handling, and persisted state-version
  compatibility remain open.

### Stage12.200 P3-05 startup restore state enum contract - 2026-09-01

- [x] `VjStartupStateStatus` is a closed C++20 scoped enum for serializer and
  restore results: `OK=0`, `INVALID_ARGUMENT=1`, `UNSUPPORTED_VALUE=2`,
  `MALFORMED=3`, `OUT_OF_MEMORY=4`, and `GLOBAL_RESTORE_FAILED=5`.
- Evidence: `docs/design/vj-runtime-startup-restore-state-enum-contract-2026-09-01.md`
  and `tests/unit/test_cpp20_semantic.cpp` verify the six discriminants and
  reject implicit conversion to `uint32_t`. The prepared-image restore-order,
  failure-injection, and relocatable-state boundary gates passed positive and
  negative VM paths with native source controls; fresh `zig build` completed
  successfully.
- Root cause: startup codec results were an unscoped enum and the preparation
  and application-runner owners compared untyped constants. The existing
  serializer/restore return path now carries one scoped state type directly,
  preserving its integer ABI and rejecting accidental status mixing. No
  workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only the startup-restore state slice. Workflow outcomes,
  exhaustive handling, and persisted old/new state compatibility remain open.

### Stage12.201 P3-05 closed-enum exhaustive handling - 2026-09-01

- [x] Require every resolved finite enum match to cover all declared variants;
  a literal or guarded payload pattern is incomplete when it covers only part
  of a variant, while unresolved/open subjects retain a conservative warning.
- Evidence: `docs/design/vj-runtime-closed-enum-exhaustiveness-contract-2026-09-01.md`,
  `tests/semantic/test_semantic_analyzer.cpp` (`44/44`), and
  `scripts/checks/runtime/check_vj_match_exhaustiveness_vm_native.sh` passed
  complete direct/call matches in VM/native and rejected the missing
  `Phase::End` fixture in both compiler lanes; fresh `zig build` completed
  successfully.
- Root cause: the existing enum coverage pass already identified missing
  variants but downgraded the deterministic closed-enum result to a warning.
  The owning semantic path now emits a hard error only when the enum
  declaration is resolved; no fallback, compatibility shim, or duplicate
  checker was added.
- Scope: closes only closed-enum exhaustive handling. Workflow outcomes,
  persisted state-variant compatibility, and the remaining P3-05 parent gate
  remain open.

### Stage12.202 P3-05 race snapshot version policy - 2026-09-01

- [x] Define append-only persisted wire-version rules for race snapshots:
  `LegacyV2=2`, `TryScopesV3=3`, `TimeoutScopesV4=4`, `RetryScopeV5=5`,
  `RetryNestedScopesV6=6`, `RetryParallelScopesV7=7`, and `Current=8`;
  unsupported values reject before snapshot allocation.
- Evidence: `docs/design/vj-runtime-race-snapshot-version-contract-2026-09-01.md`,
  `test_workflow_runtime_snapshot` passed with current/v2 restore and raw v1/v9
  rejection, the VM source compensation snapshot target exited 0, and the
  native compensation snapshot host exited 0 with `PASS`. The aggregate durable
  workflow checker was blocked before dependent rebuilds by the host disk
  watermark, so it is not completion evidence for this slice.
- Root cause: race snapshot decoding mixed raw wire integers with scattered
  magic comparisons. The owning public C++20 version vocabulary now drives the
  serializer and every race decoder section gate, while unknown values are
  rejected before allocation. No workaround, compatibility shim, fallback, or
  alias was added.
- Scope: closes only race snapshot versioning. Workflow outcomes, other
  persisted snapshot formats, the exhaustive P3-05 parent gate, and the
  restored old/new aggregate gate remain open.

### VJ-RUNTIME-SUPERSET-P3-05 — Algebraic state and pattern matching

- [ ] Use enum/state types for task lifecycle, HTTP lifecycle, compiler states,
  startup restore states, and workflow outcomes.
- [ ] Require exhaustive handling where the type is closed.
- [ ] Define versioning rules for persisted state variants.
- [ ] Evidence gate: exhaustive positive/negative source fixtures plus restored
  old/new state compatibility tests.

### VJ-RUNTIME-SUPERSET-P3-06 — Trait-style abstraction and specialization

- [ ] Define trait/interface contracts for DB drivers, HTTP transports,
  serializers, storage, schedulers, and compiler backends.
- [ ] Prefer static dispatch and monomorphization for known implementations.
- [ ] Retain explicit dynamic dispatch for plugin boundaries.
- [ ] Provide devirtualization metadata to AOT/JIT tiers.
- [ ] Evidence gate: static dispatch benchmark, dynamic plugin benchmark,
  ABI boundary test, and VM/native parity.

## Program P4 — Tiered execution, JIT, OSR, and deoptimization

### VJ-RUNTIME-SUPERSET-P4-01 — Baseline tier as the default

- [ ] Compile ordinary bytecode control flow to fast baseline code without
  requiring an environment flag.
- [ ] Cover calls, branches, loops, closures, exceptions, GC safepoints,
  debugger checkpoints, and source mapping.
- [ ] Preserve exact bytecode PC and frame metadata.
- [ ] Evidence gate: real source functions automatically reach baseline with
  zero semantic differences and no cold-start regression beyond the declared
  budget.

### VJ-RUNTIME-SUPERSET-P4-02 — Real feedback sampling

- [ ] Sample real function identity, callsite identity, receiver/value shape,
  branch behavior, loop backedges, allocation, deopt, and async suspension.
- [ ] Attribute samples to source functions and route handlers without name
  special cases.
- [ ] Persist or discard feedback according to an explicit process/image policy.
- [ ] Evidence gate: real VJBlog handler trace contains stable function/callsite
  feedback and distinguishes cold, warm, and hot periods.

### VJ-RUNTIME-SUPERSET-P4-03 — Optimizing managed-value regions

- [ ] Lower Request/Response/JSON managed values into typed frame/value slots.
- [ ] Eliminate repeated boxing, generic calls, aggregate copies, and child
  activation creation across one continuous optimized region.
- [ ] Keep dynamic boundaries explicit and measurable.
- [ ] Add shape guards, call-target guards, field-offset metadata, and invalidation.
- [ ] Evidence gate: real `/api/posts`, middleware, JSON, error, and database
  handlers show optimized-region entry rather than isolated helper promotion.

### VJ-RUNTIME-SUPERSET-P4-04 — OSR

- [ ] Define OSR points at loop backedges and other resumable hot regions.
- [ ] Capture current interpreter/baseline locals, operand stack, closure state,
  exception state, and GC roots.
- [ ] Generate an optimized entry that resumes at the exact source/bytecode PC.
- [ ] Keep OSR safe across await, exception, debugger, cancellation, and GC
  safepoints; unsupported states must remain in baseline/VM execution.
- [ ] Evidence gate: long-running loop, real route loop, closure loop, exception
  path, cancellation path, and deopt-after-OSR all produce correct results.

### VJ-RUNTIME-SUPERSET-P4-05 — Deoptimization

- [ ] Attach reconstruction metadata to every speculative optimized region.
- [ ] Reconstruct public locals, frames, closures, request scope, and pending
  error state exactly.
- [ ] Deopt on shape, type, call-target, resource, and effect violations.
- [ ] Ensure no duplicate external side effect during deopt or retry.
- [ ] Evidence gate: forced guard failures, changing receiver shapes, dynamic
  function replacement, async resume, and database error recovery.

### VJ-RUNTIME-SUPERSET-P4-06 — Tier profitability policy

- [ ] Account for compile cost, code size, memory, expected hotness, and
  deoptimization risk before admitting a function.
- [ ] Do not promote isolated functions that immediately cross an expensive
  managed boundary.
- [ ] Make promotion thresholds workload/configuration data, not function-name
  exceptions.
- [ ] Evidence gate: A/B warm curves show positive net benefit after compile
  overhead on real routes, not just synthetic integer loops.

## Program P5 — Async IO, ownership, and scaling

### VJ-RUNTIME-SUPERSET-P5-01 — Event-loop/worker-pool boundary

- [ ] Define one owner for listener handles, request frames, and response commit.
- [ ] Move blocking filesystem, DNS, compression, and database work to a
  bounded worker pool or native async backend.
- [ ] Post completion back to the owning loop with cancellation and deadline
  checks.
- [ ] Reject unbounded queue growth and expose saturation metrics.
- [ ] Evidence gate: slow DB, slow filesystem, CPU-heavy handler, cancellation,
  timeout, queue saturation, and graceful shutdown.

### VJ-RUNTIME-SUPERSET-P5-02 — Promise/async continuation state

- [ ] Define suspended frame layout, continuation identity, owned values, and
  borrowed-value prohibition across suspension.
- [ ] Resume on the original owner or explicitly transfer ownership.
- [ ] Preserve error, cancellation, request scope, and response state.
- [ ] Evidence gate: VM/native async parity, concurrent requests, abort during
  IO, timeout during IO, and shutdown while operations are pending.

### VJ-RUNTIME-SUPERSET-P5-03 — Worker/actor topology

- [ ] Define per-worker VM/GC ownership.
- [ ] Define `Send`-like transferability for immutable, owned, borrowed, and
  native values.
- [ ] Use owned transfer buffers/messages instead of shared mutable VJ heap.
- [ ] Define worker failure, restart, supervision, and request redistribution.
- [ ] Evidence gate: concurrency `1/4/16/64`, worker failure injection,
  distribution skew, no cross-owner writer, and bounded memory.

### VJ-RUNTIME-SUPERSET-P5-04 — Streaming and backpressure

- [ ] Define incremental request/body parsing and response writes.
- [ ] Add bounded response buffers and writable/pending/completed states.
- [ ] Suspend producers when the transport is not writable.
- [ ] Handle keep-alive reuse, aborts, chunked transfer, slow readers, and large
  bodies without whole-message buffering.
- [ ] Evidence gate: slow-client, large-response, upload, abort, timeout, and
  memory-ceiling fixtures against Node control.

## Program P6 — Node-class framework and ecosystem completion

### VJ-RUNTIME-SUPERSET-P6-01 — HTTP semantics

- [ ] Verify status, headers, cookies, body limits, content length, chunked
  transfer, keep-alive, abort, timeout, and malformed request behavior.
- [ ] Verify HTTP/1.1 and define HTTP/2/HTTP/3 ownership boundaries.
- [ ] Verify static files, range requests, compression, and security headers.
- [ ] Verify WebSocket upgrade and lifecycle or document an explicit package
  boundary with a tested adapter.

### VJ-RUNTIME-SUPERSET-P6-02 — Express semantics

- [ ] Verify route order, mounted routers, parameter handlers, wildcard routes,
  `next`, error middleware, async rejection, response finalization, and
  middleware short-circuiting.
- [ ] Verify ordinary typed handlers and native frame handlers have identical
  observable behavior.
- [ ] Keep `express/mod` thin and lower advanced behavior in owning modules.
- [ ] Evidence gate: canonical positive/negative tests plus real VJBlog route
  matrix; no synthetic-only closure.

### VJ-RUNTIME-SUPERSET-P6-03 — Tooling and package ergonomics

- [ ] Provide package manifest, lockfile, dependency resolution, workspace
  support, reproducible build, cache sharing, test, format, debug, profile,
  and deployment commands.
- [ ] Ensure package imports work from repository, cache, npm install, copied
  bundle, and clean machine contexts.
- [ ] Provide actionable compiler/runtime diagnostics with source locations.
- [ ] Evidence gate: a new project can install, run, test, build, package, and
  deploy without internal repository paths.

## Program P7 — Competitive evidence and release closure

### VJ-RUNTIME-SUPERSET-P7-01 — Benchmark truth

- [ ] Use identical hardware, OS, payloads, route semantics, database schema,
  warm-up policy, request counts, timeout, keep-alive, and shutdown policy.
- [ ] Randomize Node/VJ execution order.
- [ ] Repeat cold process, cold filesystem/cache, warm cache, prepared image,
  native artifact, and steady-state lanes.
- [ ] Measure startup-to-main, startup-to-listener, first request, p50/p95/p99,
  throughput, RSS, allocations, GC pauses, compiler time, JIT time, deopt,
  event-loop lag, and shutdown.
- [ ] Evidence gate: raw JSON artifacts are retained; summary claims point to
  exact reports and do not mix lanes.

### VJ-RUNTIME-SUPERSET-P7-02 — Workload matrix

- [ ] Run concurrency `1/4/16/64`.
- [ ] Run static response, JSON response, parameter route, middleware chain,
  error route, streaming response, database read, database write, auth, and
  upload workloads.
- [ ] Run source VM, cached VM, baseline, optimizing JIT, OSR, native AOT,
  startup image, and Node controls where applicable.
- [ ] Separate transport-only wins from managed handler wins.
- [ ] Evidence gate: a capability is credited only on its corresponding lane.

### VJ-RUNTIME-SUPERSET-P7-03 — Clean-machine release gate

- [ ] Build the release bundle from a clean checkout.
- [ ] Install the published package into an unrelated temporary directory.
- [ ] Run without local source imports, hidden caches, or separately supplied
  development compiler state.
- [ ] Exercise startup, migration, API, frontend/static serving, package
  dependency loading, signal shutdown, and artifact invalidation.
- [ ] Resolve the current clean-machine `vj-express/appServer.vj` compilation
  failure before assigning package or release parity.

### VJ-RUNTIME-SUPERSET-P7-04 — Close the program without maturity inflation

- [ ] Update the matrix only with observed evidence.
- [ ] Mark unresolved capabilities explicitly as open, partial, experimental,
  or external-boundary dependent.
- [ ] Do not reuse microbenchmark, synthetic frame, or warm-cache evidence as
  proof of complete VJBlog or Node parity.
- [ ] Publish a final gap report containing remaining risks, unsupported Node
  semantics, VJ-exclusive capabilities, and release acceptance boundaries.

### Recommended execution order

```text
P0 contract freeze
  → P1 incremental run/cache
  → P2 prepared artifact/startup image
  → P3 ownership/value/effect model
  → P4 baseline/JIT/OSR/deopt
  → P5 async IO/worker/backpressure
  → P6 framework/ecosystem
  → P7 competitive/release closure
```

P1 and P2 may proceed before P3 is complete. P4 must not be credited against
real Express workloads until P3's managed value/frame boundaries are stable.
P5 must not be declared complete from a callback or `poolResult` helper while
blocking work still executes on the listener owner. P7 is an evidence and
release closure phase, not a substitute for any owning implementation.

## Batch overview

| Batch | Scope | Matrix cells | Exit gate |
|---|---|---|---|
| VJ-ENG-B01 | Benchmark truth and startup instrumentation | M01-M02, M19 | Reproducible phase and cross-runtime baseline |
| VJ-ENG-B02 | Build/run, cache, and artifact separation | M03-M06, M17-M18, M25 | VJBlog starts from a clean prebuilt or embedded artifact |
| VJ-ENG-B03 | Compiler and development-service acceleration | M07 | Repeated starts and edits avoid full compiler process cost |
| VJ-ENG-B04 | VM tiers, native execution, and memory | M08-M10 | Hot-path speed improves without cold-start regression |
| VJ-ENG-B05 | HTTP, async scheduling, Express dispatch, scaling, and diagnostics | M11-M16, M21-M27 | Correctness and Node-comparable HTTP workload proof |
| VJ-ENG-B06 | Competitive closure and release integration | M20 (depends on all prior cells) | VJ wins declared workloads and ships the fast path |

## VJ-ENG-B01 — Establish truth before optimization

### VJ-ENG-B01-T01 — Build a cross-runtime benchmark harness

- Create equivalent minimal HTTP, JSON, middleware, routing, and VJBlog API
  workloads for Node/Express and VJ/Express.
- Pin hardware, OS, Node version, VJ artifact identity, environment, payloads,
  concurrency, warmup, repetitions, and result format.
- Measure process start, time-to-listen, first successful request, RSS, p50,
  p95, p99, throughput, and shutdown.
- Include I/O-bound, CPU-bound, streaming/slow-client, error, concurrent, and
  multi-core workloads. Define cold process, cold filesystem/cache, warm cache,
  and repeated-process measurements before collecting results.
- Do not report a Node comparison before both runtimes produce raw artifacts.

### VJ-ENG-B01-T02 — Instrument startup phase boundaries

- Add stable machine-readable phase timings for artifact lookup, compiler
  startup, source parse, semantic analysis, module cache load/rebuild, bytecode
  link, VM initialization, database bootstrap, and listener readiness.
- Keep telemetry disabled or near-zero overhead in normal production mode.

### B01 startup-trace checkpoint — 2026-08-26

- Added the opt-in `VJ_STARTUP_TRACE_FILE` JSONL contract with schema
  `vj.startup.v1`. Source parse, semantic analysis, IR generation, bytecode
  generation, VM execution, and startup boundaries are emitted without opening
  a file or formatting records when the variable is unset.
- `make check-vj-startup-trace` passed against the real
  `tests/express/testModListenSurface.vj` workload in both VM and native
  executable modes. Formatter tests are not part of this check.
- The native executable now emits `native.process.begin`,
  `native.runtime.init`, `native.listener.ready`, and `native.process.end` from
  the generated `main`/native runtime boundary. The cache gate now separately
  proves cold module-cache build/relink and warm `cache.load` without re-entering
  source parsing, semantic analysis, IR generation, or bytecode generation. A
  complete compiler/runtime split remains open; M02 is not marked complete.

### B01 VM startup-phase checkpoint — 2026-08-26

- Extended the same opt-in trace with `vm.create`, `vm.load.entry`,
  `vm.load.dependencies`, `vm.initialize.dependencies`, and
  `vm.initialize.entry`. The normal path only performs the existing null
  check when tracing is disabled.
- A real linked `.vjbc` execution measured `vm.create=1.287 ms` and
  `vm.load.entry=0.508 ms` on the local macOS arm64 host; the runtime/VM
  lifecycle is not the dominant source of the linked-artifact wall time in
  this fixture. Native executable trace verification is now covered by the
  same gate; cache/relink behavior is covered by the cold/warm trace lane, but
  full compiler/runtime phase separation remains open, so M02 remains unchecked.

### B01 native executable startup-phase checkpoint — 2026-08-26

- The native-link archive now owns the native artifact trace implementation,
  keeping it process-local and independent from `libvj_core`/network-plugin
  symbols. Generated native `main` records process/runtime boundaries, while
  `vj_native_net` records `native.listener.ready` only after a real successful
  `LISTEN` call.
- `make check-vj-startup-trace` builds and executes the real native fixture and
  verifies the complete native phase set. The gate does not invoke formatter
  targets.

### B01 cache/compiler-runtime separation checkpoint — 2026-08-26

- The same gate now runs an isolated cold-cache and warm-cache pair. Cold mode
  verifies source/semantic work followed by `module.cache.build`,
  `bytecode.relink`, and VM execution. Warm mode verifies `cache.load` and
  explicitly rejects source parsing, semantic analysis, IR generation, and
  bytecode generation phases.
- The graph-execution branch now emits `vm.execute.begin/end`, closing the
  previously unmeasured cold module-graph execution boundary. Formatter tests
  remain outside this gate.

### VJ-ENG-B01-T03 — Rebaseline the current API-only VJBlog path

- Measure `vj run`, warm cached `vj run`, `vj run --watch`, and the future
  packaged artifact separately.
- Update the Matrix only with observed current values and explicit limits.

### B01 evidence checkpoint — 2026-08-26

- The minimal Node/Express and VJ/`vj-express` harness is executable through
  `scripts/benchmarks/run_node_vj_http_benchmark.sh` and emits a JSON report.
- The first two-round baseline is recorded in the Matrix as provisional
  evidence. It shows a real VJ startup, throughput, tail-latency, RSS, and
  shutdown gap; no competitiveness gate is marked complete.
- The real VJBlog API-only path is now measured for cold and warm run-cache
  modes. Its 81-module cold path takes about 30.5 seconds to readiness and its
  warm path takes about 2.34 seconds; all sampled API requests returned 200.
- B01 remains open until cold filesystem/cache, watch/edit mode,
  packaged/ReleaseFast artifact, and a directly equivalent Node VJBlog API
  workload are measured under the same report contract.

### B01 measurement correction checkpoint — 2026-08-26

- RSS is now sampled while the child process is alive, after readiness and the
  workload, instead of after shutdown. The corrected two-round cross-runtime
  report records Node at 65.9–66.1 MiB and VJ at 54.7–212.9 MiB, with clean
  exit for all four children.
- The corrected report still remains provisional: VJ round one includes
  source/module compilation, and ReleaseFast, cold filesystem, watch/edit, and
  equivalent VJBlog Node workloads are not yet measured.

### B05 lifecycle evidence checkpoint — 2026-08-26

- The VJ runtime now installs shared SIGINT/SIGTERM handlers before VM
  execution; `std.net.shutdownRequested()` exposes the request to the VJ
  server loop, and `vj-express/appServer::run` stops its owned server before
  returning.
- The real VJBlog listener regression passed with 3/3 HTTP 200 responses,
  `shutdownForced: false`, exit code 0, and 131.9 ms shutdown time after
  SIGTERM. This closes the previously observed forced-shutdown defect, but it
  does not close the broader HTTP, startup, or competitiveness batches.

### B02 direct-artifact evidence checkpoint — 2026-08-26

- `vj run <file.vjbc>` now detects and loads a linked bytecode artifact directly
  through the VM, without source parsing, semantic analysis, or module-graph
  compilation. `examples/demos/hello.vj` was emitted once with
  `--emit bytecode --no-cache`, then executed from `/tmp` with exit code 0.
- This closes the direct bytecode runner implementation slice, but B02 remains
  open until the artifact metadata/invalidation contract, native executable
  startup, clean-machine VJBlog startup, and embedded/snapshot decision are
  proven.

### B02 native artifact and compiler-const evidence checkpoint — 2026-08-26

- Target-matched macOS arm64 vendor archives were staged through the existing
  release vendor lane, and `vj build vjblog/api.vj --emit exe --opt 2` produced
  a runnable native executable after canonicalizing the build entry path for
  self-package imports.
- The real native listener passed the JWT login/session/admin/refresh/logout
  flow and returned a valid EdDSA access token plus rotating refresh token.
- Native transport initially rejected a 39-byte login body as over 1 MiB. The
  owning IR builder now materializes primitive module-level const identifiers;
  the restored `API_MAX_BODY_BYTES` contract then passed login at HTTP 200.
- The canonical `make release-validate` lane now passes on the current Darwin
  arm64 host: ReleaseFast `release-macos-aarch64` build, complete real-listener
  JWT suite, and clean temporary unpacked-bundle CLI smoke all pass.
- `make check-vjblog-npm-package` also passes with an 84-file source-package
  inventory and the required React/client/JWT configuration contract; runtime
  data and build output are excluded.
- B02 remains open for artifact metadata and invalidation, embedded/snapshot
  policy, and wiring a prebuilt/build-once API runtime into the npm starter.
  ReleaseFast and native clean-bundle evidence now exist, but they do not close
  M18 or B06 because the npm package is still source-only and the broad Node
  comparison matrix is not complete.

### B02 npm launcher and native optimization checkpoint — 2026-08-26

- Added `vjblog/scripts/build-api.mjs` and `vjblog/scripts/start-api.mjs`.
  `npm run build:api` now performs one explicit native build and `npm start`
  launches the resulting artifact directly.
- A real temporary npm package with installed `vj-express`, the corrected
  public stdlib manifest, and a freshly staged macOS arm64 ReleaseFast bundle
  built the 80-module VJBlog API successfully. The direct npm start path
  returned HTTP 200 from `/health` against an isolated runtime root.
- The O1/O2 route-dispatch failure was reduced to an LLVM lowering defect:
  `IR_ALLOCA` represented VJ array locals as zero-length LLVM fixed arrays.
  LLVM SROA then collapsed the undefined storage and corrupted aggregate
  parameter propagation. The owning lowering now uses the canonical opaque
  `i64` VJ handle representation, and the focused O1/O2 aggregate ABI check
  passes.
- After the root fix, the npm starter builds with O2 by default. A real O2
  npm API artifact passed the complete JWT listener suite, including login,
  bearer session, admin reads/mutations, refresh rotation/replay rejection,
  logout, cookie-only rejection, CORS, and authentication telemetry.
- The release public-stdlib manifest now includes `std/jsonValue.vj` and
  `std/object.vj`, both required by the staged VJBlog/Express module closure.
- B02 and M18 remain open for artifact identity/invalidation, a self-contained
  published runtime decision, and clean-install evidence that does not require
  a separately supplied VJ compiler/runtime.

### Test-lane separation checkpoint — 2026-08-26

- Formatter validation is now an independent build lane. `zig build test`
  covers the compiler/runtime/product aggregate without starting the 3,888-file
  formatter source corpus; `zig build test-vjfmt` runs the formatter contract,
  grammar coverage, grammar combinations, and source corpus explicitly.
- The default aggregate no longer reaches formatter work through the language
  contract: the accidental `vjls capability closure` dependency was removed.
  Standalone REPL, exception, and stdlib targets now carry their complete
  profiling/runtime ABI dependencies and pass their focused tests. The full
  aggregate remains a separate broad verification run; it is not required for
  the formatter lane to stay independent.

### Startup listener trace checkpoint — 2026-08-26

- The listener timing is recorded in the `libvj_core` network proxy around the
  versioned plugin ABI call. The plugin remains independent of CLI trace
  symbols, while a successful `LISTEN` result emits `listener.ready`.
- `make check-vj-startup-trace` uses the real
  `tests/express/testModListenSurface.vj` fixture and verifies the listener
  phase in both VM and native executable modes. Formatter tests remain outside
  this gate.

### B02 cache-gate maintenance checkpoint — 2026-08-26

- Repaired `scripts/checks/stages/check_stage12_2_relinked_entry_cache.py` so
  it follows the current `shared-modules` layout, current module-graph output,
  and macOS `/var` versus `/private/var` canonical path behavior.
- The real isolated fixture now passes with `reused=4 rebuilt=1`: changing
  `diamondEntry.vj` rebuilds only that module, preserves the four unchanged
  module artifacts, and rewrites the linked entry artifact.
- This closes the maintained mixed-cache relink evidence slice. B02/M06 still
  require the broader artifact identity, compiler/runtime ABI invalidation, and
  clean published-package contract.

### B02 artifact identity checkpoint — 2026-08-26

- Changed the persisted run-cache identity from compiler path/size/mtime to a
  content fingerprint over the compiler/runtime executable bytes plus the VJ
  version and run-cache ABI. The cache ABI is now `14`; old manifests are
  rejected safely.
- Entry manifests now persist `binaryfp`. Validation requires that fingerprint
  and no longer invalidates a cache merely because the compiler was copied to a
  new path or its filesystem timestamp changed.
- Real isolated verification passed with
  `scripts/checks/stages/check_stage12_2_artifact_identity.py`: unchanged
  compiler bytes reused the module cache, a timestamp-only change reused it,
  and changed compiler bytes rebuilt it.
- The complete B02 application artifact contract remains open: this closes the
  compiler identity sub-slice only; target identity, native dependency identity,
  self-contained published artifacts, and clean-install startup still require
  separate evidence.

## VJ-ENG-B02 — Separate build from application startup

### VJ-ENG-B02-T01 — Define the application artifact contract

- Specify native executable and portable bytecode bundle formats, metadata,
  target identity, VJ ABI, stdlib ABI, source/API fingerprints, and failure
  behavior.
- Make `vj build` emit a runnable application artifact rather than only a
  compiler-oriented intermediate output.

### VJ-ENG-B02-T02 — Add a direct artifact runner

- Add a supported command that starts an application artifact without loading
  the source entrypoint or rebuilding its module graph.
- Prove the artifact from a clean working directory and clean HOME.

### B02 direct bytecode artifact checkpoint — 2026-08-26

- `vj run <artifact.vjbc>` is now covered by
  `scripts/checks/stages/check_stage12_2_bytecode_artifact.py`. The gate builds
  a linked bytecode artifact, runs it from an isolated working directory and
  HOME, and confirms that parsing, semantic analysis, and module-graph phases
  are absent from the execution trace.
- Bytecode deserialization now rejects any major, minor, or patch version that
  does not exactly match the runtime serializer contract. The gate rebuilds a
  valid-checksum artifact with an incompatible version and verifies safe
  rejection before VM execution.
- This closes the direct portable bytecode runner slice. Native application
  bundles, embedded assets, and clean published npm startup remain separate
  B02/B06 work.

### VJ-ENG-B02-T03 — Fix cache identity and invalidation

- Remove avoidable invalidation caused by compiler binary timestamps.
- Invalidate only when source content, compiler/runtime ABI, target, native
  dependency identity, or explicit configuration changes.
- Add negative tests proving stale artifacts are rejected safely.

### VJ-ENG-B02-T04 — Make VJBlog launcher fast by default

- Do not run `zig build` on every `make vjblog-dev-full` when a valid host
  artifact exists.
- Keep an explicit rebuild flag for compiler/native changes.
- Keep generated cache cleanup explicit and documented rather than coupling it
  to ordinary startup.

### B02 launcher fast-path checkpoint — 2026-08-26

- `run_local.sh` and `run_local_full.sh` now discover and reuse the unique
  canonical host artifact. They invoke Zig only when no artifact exists or
  when `VJBLOG_REBUILD` is explicitly non-zero.
- Both launchers now default `VJ_RUN_CACHE_DIR` to
  `$VJBLOG_ROOT/.vj-run-cache`, keeping the source/module cache persistent with
  the selected local runtime root. Cache cleanup remains explicit.
- `python3 scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` passed
  with `ZIG=/usr/bin/false`: the warm API cache hit, `/health` returned 200,
  React returned HTTP 200, and no Zig build was invoked.

### B02 AOT cold-start revalidation checkpoint — 2026-08-30

- Rebuilt the real VJBlog API and migration executable with
  `npm --prefix vjblog run build:api`; both AOT artifacts built successfully.
- A source-lane cold probe reached readiness in `8032.3 ms` with about
  `240.4 MiB` RSS. The same isolated runtime through the prebuilt native API
  reached readiness in `1025.4 ms` with about `11.3 MiB` RSS; both returned
  HTTP 200 for `/health` and `/api/posts`.
- A separate native eight-request probe reached readiness in `109.9 ms` after
  the artifact was warm, but still reported `route_plan_hits=0` and
  `dispatch_avg_ms=3.920`; native artifact startup is therefore no longer the
  primary blocker, while managed middleware/error lowering remains open.
- This checkpoint is diagnostic only: it is one macOS arm64 round, has no
  equivalent Node VJBlog application, and does not close the full benchmark
  gate. Formatter remains outside the batch and was not run.

### B05 native managed-route activation checkpoint — 2026-08-30

- Fixed the native route-plan blockers found by a real listener: logger/CORS
  state is now represented at the response boundary, error middleware record
  kind `3` is compiled from `errorMiddlewareHandlers`, and managed middleware
  retains a heap-owned Request frame context even when the route handler uses a
  frame sidecar.
- Fixed the callable ABI for middleware `next()`: a VJ first-class function
  receives a zero-argument code pointer, not a `(argc, argv)` VjNative object.
- `zig build` passed, and the real JWT HTTP integration passed with the AOT
  artifacts. The native listener returned 200 for health/public API routes;
  the profile reported `route_plan enabled=1`, eleven exact routes, and
  `route_plan_hits=3/3` in the diagnostic probe.
- This is a real correctness and activation checkpoint. The measured
  two-request result (`118.2 req/s`, `9.22 ms` median, `1135.1 ms` cold
  readiness) is not a Node parity claim and does not close the sustained
  throughput gate. Formatter remains an independent line and was not run.

### B05 follow-up: managed dispatch and benchmark transport — 2026-08-30

- Added separate thread-local monomorphic entries for the fixed two-argument
  and three-argument native call sites. The shared slot was being evicted by
  the normal middleware-then-route sequence.
- Corrected the VJBlog baseline client to use a keep-alive `http.Agent`, so
  the client transport matches the Node HTTP harness.
- Repeated real listener runs remained at `104.5–105.6 req/s`, with native
  dispatch at `5.732–5.761 ms` per request. The changes are verified and
  semantically safe but do not materially reduce the bottleneck.
- The next implementation owner is typed Request/Response materialization and
  request-scope lifecycle, not another signature-cache layer. Formatter is
independent and was not run.

### B05 root-cause fix: request-path metadata registration — 2026-08-30

- Removed linked introspection metadata registration from the per-request typed
  Request path. Registration is now `std::call_once` and occurs while building
  the immutable native route plan.
- Real stage timing confirmed the cause: metadata registration previously took
  `4.8–10.4 ms` per request; typed Request construction now takes
  `0.018–0.112 ms`.
- The real 80-request, concurrency-8 native VJBlog run passed `80/80` HTTP
  200 responses, reached `157.0 req/s`, and reported `2.427 ms` average native
  dispatch. This closes one major runtime hot-path defect, not the complete
 Node parity gate. Formatter is independent and was not run.

### B05 fixed-arity hot-entry ownership correction — 2026-08-30

- Corrected the implementation binding so `_call_fn2` uses the fn2
  thread-local monomorphic entry and `_call_fn3` uses the fn3 entry. The
  previous code had the two slots crossed, so the middleware/route call shapes
  continually evicted each other despite having separate cache storage.
- `zig build` passed. The repeated real VJBlog listener benchmark passed
  `80/80` HTTP 200 responses and reached `161.6 req/s` at concurrency 8,
  compared with `157.0 req/s` immediately before this correction.
- This is an observed dispatch-cache defect fix, not completion of the Node
  parity gate. Managed boxing and request-scope lifecycle remain open.
  Formatter is independent and was not run.

### B05 request-scope ownership lookup correction — 2026-08-30

- Replaced the linear scans in `native_request_scope_owns_aggregate()` with
  membership checks against the existing thread-local request ownership sets.
  This preserves the ownership model while removing an O(n) lookup from every
  argument retain/release operation.
- The repeated real listener benchmark remained statistically unchanged at
  `161.5 req/s`, with `80/80` HTTP 200 responses. The change is therefore
  recorded as a complexity fix, not as a material throughput claim.
- `zig build` and the native pipeline remain green; formatter is independent
  and was not run.

### B05 request-return tracking early exit — 2026-08-30

- Moved the request-local nursery check to the beginning of
  `native_track_returned_aggregate()`. Synchronous values no longer pay the
  aggregate decode/classification cost before being discarded as local;
  explicit async roots retain the normal tracking path.
- The real 80-request, concurrency-8 listener run remained effectively
  unchanged at `161.7 req/s`, with `80/80` HTTP 200 responses. This closes a
  redundant bookkeeping path and identifies managed boxing/handler dispatch as
  the next dominant owner; it is not a throughput-parity claim.
- `zig build` passed; formatter remains independent and was not run.

### B05 stable pointer-call inline fast path — 2026-08-30

- Added a checked monomorphic fast path for fixed pointer-only fn2/fn3
  signatures. Cache hits use validated pointer normalization and a direct call;
  misses and other signatures remain on the checked implementation.
- Rebuilt AOT API benchmark: `80/80` HTTP 200 responses and `168.1 req/s` at
  concurrency 8, up from `161.7 req/s`. This confirms the managed middleware
  call boundary is a material hot-path owner, but does not close Node parity.
- Formatter is independent and was not run.

### B05 route-plan middleware target binding — 2026-08-30

- [x] Validate eligible fixed pointer-only middleware targets while building
  the immutable route plan and invoke the cached target on the request path.
- [x] Preserve the checked dispatcher for closures, frame handlers, variadic
  signatures, error middleware, and all validation misses.
- [x] Pass the latest `zig build`, native pipeline (`275/275`), and real JWT
  HTTP listener integration.
- [x] Rebuilt AOT VJBlog listener measured `168.8 req/s`, p50 `47.16 ms`,
  p95 `50.35 ms`, and `80/80` HTTP 200 responses at concurrency 8.
- [ ] Continue with the generic managed Request/Response region; this small
  target-binding gain is not Node-parity credit.

Formatter is independent and was not run.

### B02 linked-artifact initialization checkpoint — 2026-08-26

- Linked `.vjbc` artifacts now serialize their ordered dependency-module
  initializer names. `vj run <artifact.vjbc>` executes those initializers
  before the entry function, closing the real failure where `vjblog` could
  load the artifact but could not bootstrap its SQLite schema.
- The direct VJBlog path now requires the explicit package root exported by
  both local launchers; this keeps package assets external and relocatable
  instead of baking an absolute source path into the artifact.
- The run-cache ABI advanced to `15`, invalidating artifacts produced before
  the linked-initializer serialization contract. The real fast-launcher gate
  passed after regeneration: three API and React starts reached readiness,
  reused the same linked artifact and service PID, and recovered after an
  owned compiler-service termination.

### VJ-ENG-B02-T05 — Define snapshot and embedded application artifacts

- Decide whether VJ supports only native/bytecode bundles or also embedded
  assets and serialized startup state comparable to Node SEA/code-cache/
  startup-snapshot modes.
- Record target, ABI, dependency, and runtime-state invalidation rules; a
  snapshot or code cache must never be reused across an incompatible target.
- Add a clean-machine test proving the selected artifact mode starts without
  source-graph compilation.

### B02 compiler-free full-launcher checkpoint — 2026-08-30

- Added `scripts/product/vjblog/run_local_native_full.sh` and the
  `make vjblog-native-full` target. The launcher consumes the prebuilt API and
  migration executables directly, keeps the React client as a separate Vite
  process, performs an absent-database migration before API startup, and
  rejects missing artifacts instead of falling back to compilation.
- A real isolated run passed with `ZIG=/usr/bin/false`: native migration,
  `/health`, React root readiness, and process cleanup all succeeded. This
  separates the compiler-service development workflow from the Node-like
  application-start workflow. It does not close snapshot/embedded-state work,
  cold-filesystem measurement, or the equivalent Node VJBlog benchmark.

### B02 default runtime selection checkpoint — 2026-08-30

`run_local_full.sh` now treats the durable native API artifact as the default
`auto` runtime when its API, migration, and artifact manifest are present. This
prevents the ordinary one-line launcher from entering the linked bytecode VM
startup path after AOT artifacts have already been built. `VJBLOG_RUNTIME_MODE=vm`
pins the existing compiler-service/source contract, while
`VJBLOG_RUNTIME_MODE=native` requires the native artifacts and fails closed when
they are absent. `check-vjblog-fast-launcher` explicitly selects `vm` because it
tests compiler-service reuse; its real four-launch readiness and recovery gate
passes after the mode boundary was added. Formatter remains outside this batch.

### B02 artifact-mode boundary checkpoint — 2026-08-26

- Added `docs/design/vj-application-artifact-contract-2026-08-26.md` as the
  current artifact authority. The supported modes are linked portable `.vjbc`
  bundles and target-specific native executables.
- The current release explicitly does not support VM snapshots, V8-style code
  caches, or serialized startup state. VJBlog static assets, migrations, and
  runtime data remain visible package/runtime-root inputs.
- Target, VM/native ABI, compiler/runtime, native dependency, and configuration
  invalidation rules are now explicit. Snapshot/embedded-state implementation
  remains deferred to a separately versioned artifact contract.

### VJ-ENG-B02-T06 — Bound application readiness validation

- [x] Remove the serialized database-probe fan-out from the API boot path.
  `validateBlogApplication()` previously opened SQLite and issued five separate
  `sqlite_master` probes followed by four independent count queries before the
  listener could be created. `schemaHealthValue()` now uses one schema-inventory
  query and one conditional aggregate-count query while preserving the existing
  readiness fields and fail-closed behavior.
- [x] Rebuild the native API artifact and pass the real HTTP JWT listener gate,
  including login, Bearer session, admin reads/mutations, refresh rotation,
  replay rejection, logout, CORS, and no-cookie assertions.
- [x] Re-measure and attribute the remaining pre-listener interval. Before the
  router fix, the opt-in native trace recorded `native.auto_handlers.begin/end`
  at `0.133/0.135 ms` and `native.listener.ready` at `217.108 ms`; the minimal
  AOT Express listener reached readiness at `1.827 ms`. After replacing the
  per-route full `rMake()` rebuild with incremental route metadata maintenance,
  VJBlog AOT listener readiness fell to `84.459 ms` while the listener call
  itself remained `1.573 ms`. This task does not close the VJ engine snapshot,
  module-cache, or native-tier gaps.

### B01/B02 readiness-measurement correction — 2026-08-30

- An isolated native API artifact probe on a fresh runtime root recorded
  `native.listener.ready` at `81.227 ms`, while the external loop waiting for
  the first successful `/health` response recorded `817.317 ms`. Repeated
  health requests after the first response were about `14 ms`, and
  `/api/metadata` was about `16 ms`. The larger number therefore includes
  first-request/bootstrap effects and probe scheduling; it is not a valid
  substitute for the native listener-start interval.
- The benchmark contract must report three separate values: process spawn to
  listener-ready, listener-ready to first successful application probe, and
  steady-state request latency. A Node comparison using only
  `spawn -> GET /health 200` conflates runtime startup with the health handler
  and database bootstrap.
- This does not remove the remaining gap: the measured VJBlog native
  application path still spends roughly `80 ms` before listener readiness, and
  the equivalent VJBlog Node application has not yet been measured. The next
  optimization target remains application graph construction/snapshot restore,
  not another transport micro-optimization.

### VJ-ENG-B05-T02A — Incremental route registration metadata

- [x] Stop rebuilding every route pattern and the complete exact-route index
  after each new route. Route registration now appends only the new pattern and
  index entry while cloning the exact-route map when persistent-value safety
  requires it.
- [x] Pass `zig build test-express-stress`, including nested-router, mixed-method,
  parameterized-route, and full request/response stress coverage.
- [x] Record the real AOT startup result: VJBlog pre-listener time decreased
  from `217.108 ms` to `84.459 ms`; the real JWT HTTP listener gate also passed
  login, refresh rotation/replay rejection, logout, CORS, and admin-route checks.
- [ ] Re-run randomized cross-runtime startup rounds before assigning a general
  Node startup-performance claim.

### B05-T02B — Batch route-table construction checkpoint — 2026-08-30

- [x] Add a generic Express route-batch builder that derives route patterns and
  exact-route indexes once while preserving the persistent `Router` value
  contract. The VJBlog read, auth, and mutation registration groups now use the
  same core path; no VJBlog-specific compiler special case was added.
- [x] Rebuild and run `zig build test-express-stress`; nested-router, mixed-method,
  parameterized-route, and request/response stress cases passed.
- [x] Rebuild the real AOT API and pass the complete HTTP JWT integration gate,
  including Bearer login/session, admin CRUD, refresh rotation/replay rejection,
  logout, CORS, and no-cookie assertions.
- [x] Re-measure the same isolated VJBlog artifact: application bootstrap fell
  from `77.835 ms` to `32.354 ms`, mutation registration from about `48.8 ms` to
  `16.9 ms`, and native listener readiness from `81.227 ms` to `35.228 ms`.
- [ ] Measure a directly equivalent Node VJBlog API and run randomized rounds;
  the result is a VJ improvement, not yet a Node competitiveness claim.

### B05-T02C — Collection-cost audit — 2026-08-30

- [x] Verify the lower-level collection primitive before scheduling another
  speculative optimization. Native `std.array.push` uses a mutable backing
  store with geometric capacity growth, so append is amortized `O(1)`; it is
  not the source of the former quadratic route-registration behavior.
- [x] Keep persistent-value safety at the object-index boundary: the expensive
  operation was repeated exact-route object cloning and full derived-index
  rebuilding, which is now avoided by the batch builder.
- [ ] Do not add an array reserve workaround to the startup path. The next
  architecture slice is application-state snapshot/restore, where immutable
  module and route data can be loaded without executing the bootstrap graph.

### B05 HTTP benchmark checkpoint — 2026-08-30

- [x] Run the maintained ReleaseFast Node/VJ HTTP harness after the route-table
  change, without running formatter tests. On the `shape` workload at 400
  requests and concurrency 16, VJ native measured `44.1k req/s` with mean p95
  latency `0.74 ms`; Node/Express measured `17.2k req/s` and `1.66 ms`.
- [x] Repeat the middleware workload under the same harness. VJ native
  measured `45.1k req/s` with mean p95 `0.69 ms`; Node/Express measured
  `15.7k req/s` and `2.14 ms`. This supplies a native HTTP/dispatch result,
  not a claim about the full VJBlog API.
- [ ] Reconcile the harness's native `spawn -> first health` value (about
  `224 ms`) with its trace-level listener-ready value (about `1.2 ms`) before
  using startup numbers in a cross-runtime claim. The two measurements cover
  different boundaries and must remain separate.

## VJ-ENG-B03 — Reduce development startup cost

### VJ-ENG-B03-T01 — Persistent compiler/module service

- Add a compiler daemon or long-lived watch process that owns the semantic
  loader and module graph across application restarts.
- Reuse the completed Stage12.2 dirty-closure planner; do not fall back to
  unconditional full recompilation.

### B03 compiler-service prototype checkpoint — 2026-08-26

- Added `vj compiler-service <entry.vj>` with stdin or POSIX Unix-socket line
  protocols consisting of `status`, `refresh\t<changed-module>`,
  `refresh-all`, and `quit`.
- The service keeps one parser/semantic/module-loader lifetime and publishes
  refreshed cache artifacts through the existing dirty-closure transaction.
- `python3 scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` passed:
  two real VJBlog API + React launcher starts reused the same persistent
  compiler-service PID; the second service refresh completed with
  `rebuilt=0, reused=81` and both application instances reached readiness.
  The gate then terminated that owned service and verified a third launcher
  start recovered with a new service PID and reached readiness.
- `python3 scripts/checks/stages/check_stage12_2_compiler_service.py` passed:
  one socket service compiled the five-module fixture, then a leaf edit rebuilt
  one module and reused four (`rebuilt=1`, `reused=4`) in the same process. The
  recorded run measured `initial_ready=0.145s`, `leaf_refresh=0.043s`, and
  `clean_refresh=0.029s` on the current macOS host.
- `run_local.sh` and `run_local_full.sh` now ensure the service in development
  mode; `VJBLOG_COMPILER_SERVICE=0` disables it, and
  `make vjblog-compiler-service-stop` stops only the owned service.
- B03 is still open for cancellation semantics and broader development
  workflow coverage; launcher lifecycle ownership, cross-application reuse,
  edit/reload timing, and owned-service crash recovery are now covered by real
  gates.

### B03 unchanged-artifact consumption checkpoint — 2026-08-28

- A repeated launcher no longer treats simultaneous Debug and ReleaseFast
  artifacts as if no artifact existed. The shared resolver selects Debug for
  local development by default, honors an explicit configuration or canonical
  root, and invokes Zig only when that selected artifact is absent or an
  explicit rebuild is requested.
- `refresh-all` no longer materializes module bytecode, relinks the entry, or
  rewrites the manifest when no source fingerprint changed. The five-module
  gate observes `materialized=0`, an unchanged linked-artifact identity, and a
  clean refresh rounded to `0.000s` on the current macOS host.
- A compiler-service restart now validates and consumes an existing linked
  artifact instead of rebuilding it. The same gate observes `rebuilt=0`,
  `reused=5`, `materialized=0`, and `0.081s` restart readiness while preserving
  inode, nanosecond mtime, and size.
- `make check-vjblog-fast-launcher` is self-contained: it prepares an isolated
  cache, starts the real API and React client twice, proves service PID and
  artifact-identity reuse, kills the owned service, proves recovery, and
  removes both temporary cache and runtime roots.

### VJ-ENG-B03-T02 — Precompile stdlib and framework bundles

- Ship reusable stdlib and VJ Express bytecode/native bundles keyed by ABI and
  target.
- Keep application-specific compilation limited to the application closure.

### B03-T02 native bundle checkpoint — 2026-08-26

- The maintained native bundle is built from `src/runtime/nativeLinkEntry.vj`
  into `libvj_stdlib_native.o`; it covers the VJBlog Express closure and the
  product stdlib native ABI used by the current API.
- `zig build` now emits `lib/libvj_stdlib_native.o.manifest`, and
  `make check-vjblog-native-bundle` passed. The sidecar binds the bundle,
  native-link archive, source-entry hash, VJ version, and target identity;
  stale or incomplete bundle metadata cannot be treated as release evidence.
- `make check-vjblog-split-native` passed with `VJ_NATIVE_SPLIT_APP=1`: the
  real VJBlog API produced a linked native executable from 50 application
  modules while reusing the prebuilt stdlib bundle. The observed host run was
  `23.253s` at O0; this is evidence, not a Node comparison or a release
  performance guarantee.
- Full stdlib coverage, a separately distributable framework bundle, and a
  portable stdlib bytecode bundle remain open; the split-TU switch therefore
  remains opt-in.

### B03-T02 relocatable bytecode-pack checkpoint — 2026-08-28

- ReleaseFast installation now builds 55 per-module stdlib/VJ Express
  artifacts from the dependency-only `src/runtime/modulePackEntry.vj`. The VM
  pack is separate from the native single-translation-unit entry because their
  ownership and linking contracts differ.
- Run-cache ABI 18 uses `std/<relative>` and `package/<relative>` identities for
  distributable modules. Manifests retain diagnostic source paths but bind
  source, compiler, exported API, dependency API, and bytecode content. They no
  longer persist build-machine artifact paths.
- An ordinary cold run seeds valid installed artifacts, materializes only the
  application entry, links initializer order into one self-contained artifact,
  and executes it directly. It no longer validates, deserializes, and VM-loads
  the same dependency graph repeatedly. The 29-module Express fixture reused
  28 dependencies and rebuilt one entry; `listener.ready` moved from the prior
  `1,040.3 ms` source baseline to `649.3 ms`, while a warm linked-cache run
  reached it in `14.1 ms`.
- `make check-vj-portable-module-cache` proves cross-install-root relocation,
  changed-source invalidation, and deliberate bytecode-corruption rejection.
  `make check-vj-startup-trace` proves cold pack use, one-entry rebuild, linked
  initializer execution, warm zero-compiler startup, and native trace parity.
  Module tests pass `60/60` plus `35/35`; W15 reports `69` tests and `0 failed`.
  Formatter remains an independent lane and was not run.
- B03-T02 remains open. The installed pack still does not hydrate a
  relocatable semantic interface, so source startup spends about `216.5 ms` in
  semantics. Relinking also rereads the per-module pack and costs about
  `145.5 ms`; the next slices are semantic-interface hydration and an aggregate
  archive/link image, not more listener micro-optimization.

### B03-T02 relocatable semantic-interface checkpoint — 2026-08-28

- The installation now publishes one fail-closed `semantic-interface.vjsi`
  image for the complete 54-module stdlib/VJ Express dependency graph. It
  restores one shared type graph, finalized module symbols, export ownership,
  import edges, overloads, and original API/dependency fingerprints before the
  application entry is analyzed.
- The image uses logical `std/` and `package/` identities and validates every
  current dependency source by content and size before publishing any module.
  Relocation is allowed, while a changed or corrupt dependency rejects the
  complete image and returns to the source-owned compiler path.
- A fresh Debug Express run loaded all 54 semantic modules in `40.83 ms`; total
  entry semantic analysis completed in `52.21 ms`, versus roughly `624 ms`
  when the same dependency graph was rebuilt from source in the diagnostic
  run. Bytecode planning then reused all 54 installed dependency artifacts and
  rebuilt only the application entry.
- B03-T02 remains open for the aggregate executable bytecode image. The cold
  run still opens and relinks 54 per-module `.vjbc` files; this is now the
  dominant artifact-stage cost and must be replaced by one validated aggregate
  input rather than optimized as repeated filesystem work.

### B03-T02 aggregate bytecode checkpoint — 2026-08-28

- The installation now publishes one `stdlib-express-aggregate.vjbc` beside
  the semantic image. The semantic image binds its exact content hash and size,
  so either artifact is rejected atomically when the pair is stale, corrupt,
  relocated incorrectly, or built by a different producer.
- Cold application startup reads the 54-module dependency closure once, keeps
  its embedded initializer order, compiles only the application entry, and
  links those two inputs. It no longer opens and deserializes 54 dependency
  bytecode files. The new relocation gate proves cold reuse (`54` dependencies,
  one rebuilt entry), warm linked-cache execution, aggregate corruption
  rejection, dependency-source invalidation, and successful execution from a
  staged installation.
- The bytecode linker's constant merge was an algorithmic startup defect: each
  incoming constant linearly scanned every constant already emitted, making
  aggregate linking quadratic. Deterministic hash interning now preserves the
  prior integer, string, boolean, null, zero, and NaN equality contracts while
  reducing the observed Debug aggregate-plus-entry relink from roughly
  `443 ms` to `57.1 ms`. The same real-listener trace reached
  `listener.ready` in `294.0 ms`; `/health` returned HTTP 200.
- Run-cache ABI 20 fingerprints the project-owned `libvj_core` in dynamic
  builds and the executable in static builds. CLI-only presentation changes no
  longer invalidate every bytecode artifact, while parser/semantic/IR/
  bytecode/linker producer changes do. The producer identity is content-based,
  so equivalent copies made by Zig installation share a cache key instead of
  being invalidated by device/inode/mtime/ctime metadata. The semantic image
  authenticates the same producer identity and compile-input fingerprint, and
  full content hashing remains mandatory when the cache is published.
- The aggregate is now a true dependency image. The bytecode linker has an
  explicit no-entry dependency-image mode, and the build-only
  `modulePackEntry.vj` is excluded from the installed image. This fixes the
  root entry-ownership defect where the aggregate's empty `main` could shadow
  the application `main` and return success without opening the listener.
- Semantic-interface synthesis now preserves generic function/type parameters;
  the source compiler lane never consumes interface-only ASTs; relative package
  identities are anchored to the same prepared project root as source imports;
  and empty string constants can no longer become a silent `UINT16_MAX`
  bytecode index.
- Latest isolated Debug evidence after extending producer identity to the cold
  semantic-pack path: cold semantic analysis completed in `47.9 ms`,
  aggregate-plus-entry relink completed in `42.2 ms`, VM execution completed in
  `18.1 ms`, and total runtime to successful listener execution was `199.7 ms`,
  down from the prior `400.4 ms`. The warm linked cache loads in `16.4 ms` and
  completes in `34.3 ms`, down from the earlier `213.8 ms` path that rehashed
  `libvj_core` at every launch. The remaining cold work is entry compilation/
  relink plus process, dynamic-library, runtime, and framework initialization;
  it is not attributed to listener transport.
- `zig build`, `check_vj_startup_trace.py`,
  `check_vj_semantic_aggregate_pack.py`, `zig build test-module` (`60/60` and
  `35/35`), `zig build test-linker-diagnostics` (`25/25`), and
  `git diff --check` pass. Formatter remains an independent lane and was not
  run.
### B03-T02 split-image completion checkpoint — 2026-08-28

- Run-cache ABI 22 defines an authenticated `split` layout: the content-addressed
  application entry bytecode and the installed dependency aggregate remain two
  independent images. The manifest binds both paths and both content identities;
  cold and warm startup no longer invoke the bytecode linker.
- VM module loading now has explicit entry-image selection. Dependency images
  register first, the application image registers last and owns final symbols,
  and the VM executes the dependency image's persisted initializer list before
  entering the application's `__vj_init`/`main` path. This is an owner-level VM
  contract rather than a CLI-only skip-link flag.
- The split layout distinguishes installed semantic-interface modules from
  project-local dependencies. Only the former are owned by the authenticated
  aggregate; local modules retain executable artifacts in the manifest. The
  dependency graph records both imports and `export ... from` / `export * from`
  edges, loads local images dependency-first, and executes aggregate and local
  initializers without duplication. `testReexportContract.vj` passes on both
  cold materialization and the following ABI-22 cache hit; the full native
  pipeline passes `273/273`.
- Split-image eligibility requires the installed semantic/aggregate pair to
  have passed authentication in the current process. Corrupt semantic or
  aggregate content falls back to source/per-module compilation and does not
  re-enter the rejected image. The relocation gate additionally mutates an
  already cached dependency image and proves the warm manifest rejects it.
- Latest isolated Debug evidence for the 54-dependency real-listener fixture:
  semantic analysis `47.8 ms`, entry materialization `57.6 ms`, split-image
  deserialization `16.2 ms`, dependency load `3.28 ms`, entry load `0.49 ms`,
  dependency initialization `0.13 ms`, and listener readiness `175.7 ms`.
  Warm startup validated and loaded both images in `15.9 ms` and completed in
  `34.7 ms`. The former `42.2 ms` aggregate-plus-entry relink is absent.
- `zig build`, startup trace, complete-install relocation, semantic corruption,
  aggregate corruption, changed-source invalidation, warm dependency-image
  corruption, VM `81/81`, module `60/60` plus `35/35`, and linker diagnostics
  `25/25` pass. Formatter remains independent and was not run.
- VJ-ENG-B03-T02 is complete: reusable stdlib/VJ Express native and bytecode
  bundles are keyed by target/compiler ABI, while an ordinary application cold
  run compiles only its application entry closure. Runtime-state snapshots and
  fully precompiled application entry delivery remain separately owned by
  M25/M18 and are not hidden inside this task.

### B03-T02 entry-only planning and bytecode-load checkpoint — 2026-08-28

- Once the installed dependency image has authenticated successfully, the cold
  entry planner no longer reopens and revalidates 54 per-module cache manifests.
  It plans the application entry only and records exact dependency file
  identities in the split manifest. Planning fell from `48.0 ms` to `1.17 ms`;
  manifest publication no longer emits redundant dependency API fingerprints or
  forward/reverse graph edges for a runtime layout that consumes one aggregate.
- Bytecode image validation used the correct IEEE CRC32 polynomial but evaluated
  eight branch-heavy bit steps for every byte. The equivalent table-driven
  implementation preserves the serialized checksum contract and corruption
  rejection while reducing the observed 471 KiB dependency-image deserialize
  from `16.1 ms` to `3.23 ms` in the Debug build.
- In the latest isolated real-listener sample, semantic analysis was `49.6 ms`,
  entry materialization was `10.2 ms`, dependency/entry image loading was
  `3.23 ms`, and `listener.ready` occurred at `106.7 ms`. The warm cache loaded
  both images in `3.39 ms` and reached the listener at `21.2 ms`. These are one
  diagnostic pair, not randomized Node/VJ competitiveness evidence.
- `zig build`, `zig build test-bytecode` (`44/44`), startup trace, semantic/
  aggregate relocation and corruption checks, and `git diff --check` pass.
  Formatter remains independent and was not run. The dominant remaining cold
  block is semantic-pack authentication and hydration (`44.7 ms` in this
  sample), owned by the runtime-state/application snapshot work in M25/M18.

### B03-T02 builtin capability-boundary checkpoint — 2026-08-30

- `VjVMConfig.stdlib_capabilities` and the application-runner equivalent now
  select builtin registration groups explicitly. The compatibility default is
  `VJ_VM_STDLIB_ALL`, so existing VM, CLI, and test callers retain the full
  registration contract unless an application host opts into a profile.
- `vj-server` now uses a VJBlog profile covering its actual HTTP, filesystem,
  database, crypto/JWT, markdown, task, process, and logging dependencies.
  The real linked-VJBlog server gate passed after this change: unprovisioned
  schema contract, listener, data-plane no-write, health, clean shutdown, and
  startup trace all passed. Observed trace values were `artifact.load=19.814ms`,
  `vm.create=0.548ms`, `module.initialize=22.930ms`; these are attribution
  evidence, not a claimed cross-runtime speedup.
- This closes only the builtin registration boundary. The installed module
  pack still builds 55 modules and the application still has no serialized
  VM startup state. The next task remains a capability-specific dependency
  image plus safe snapshot/preinitialization, with external handles rebound at
  launch rather than copied into a snapshot.

### B03-T02 lazy module-function checkpoint — 2026-08-30

- Linked VM loading now materializes only exported functions, qualified
  cross-module bindings, and explicit module initializers. Unqualified private
  helpers are created on first direct call or closure creation through the
  module cache's canonical function path. Interpreter and mid-tier direct
  calls share that path; no fallback name-resolution shim was added.
- A real split-image run initially exposed a missing qualified helper
  (`rewriteAnchorSlice`). The loader contract was corrected to treat qualified
  function names as executable module-interface bindings. After the fix,
  `zig build -Doptimize=Debug`, `zig build test-module` (60/60), the Express
  application smoke, the focused VM lazy-materialization regression
  (`vm_mid_tier_executes_direct_function_call`, 1/1), and
  `make check-vj-server-linked-vjblog` passed.
- A second regression was found by running the HTTP benchmark from fresh
  source with `VJ_RUN_CACHE=0`: first-class private handlers such as `health`
  were emitted as global loads but were not published by the lazy loader. The
  loader now scans valid bytecode instruction ranges for global-name references
  and materializes only matching private functions. The fresh Debug artifact
  now starts the benchmark server and returns `GET /health` with `200 OK` and
  `{"status":"ok"}`; the linked VJBlog gate also passes. This closes the
  function-value semantic gap without reverting to eager materialization.
- This is a verified reduction of eager managed-object construction, not a
  startup-snapshot completion claim. VM/GC/module state is still rebuilt after
  process launch; B03-T02 remains open for a relocatable preinitialized image
  and its invalidation/handle-rebinding contract. Formatter remains outside
  this verification path.

### B03-T02 compiler-service warm-path measurement — 2026-08-30

- The development launcher still asks the persistent compiler service to run
  `refresh-all` before returning the linked artifact. This is intentional for
  source-change detection, but it is not equivalent to Node's ordinary
  precompiled application launch: a service restart after the compiler
  identity changed took `18.066 s` on the current macOS host, while the same
  unchanged service returned its artifact in `0.194 s`.
- This separates two products that must not be conflated: development source
  freshness (compiler-service refresh) and production-like startup (validated
  linked/native artifact). The next startup slice must make the freshness
  check incremental or event-driven while preserving content-addressed
  invalidation; it must not weaken same-content/same-metadata corruption
  detection. Formatter is independent and was not run.

### B03-T02 test isolation and post-fix comparison checkpoint — 2026-08-28

- `zig build test-vm` previously installed its test executable, production
  `libvj_core`, and network backend into the shared artifact root. The test
  passed but changed the installed core hash after the semantic/module pack had
  been published. A subsequent source process correctly rejected the stale pack
  and rebuilt 28 modules, producing a misleading `6.90 s` readiness result.
- The VM test now stages its executable, emitted core, and final dynamic network
  backend in one cache-owned test bundle. It still passes `81/81`; the production
  core SHA-256 is identical before and after the test. A real benchmark entry
  then loads all 54 semantic modules, compiles only its entry, and uses the split
  image instead of the old `aggregate=no` relink path.
- A two-round, 400-request, concurrency-16 diagnostic on the same host observed
  Node readiness at `61.5/58.1 ms` and VJ source readiness at
  `109.4/110.6 ms`. The freshly linked VJ native executable showed a macOS cold
  artifact first round (`1046.6 ms`) and an `84.7 ms` second round; its internal
  listener trace was only `3.18/2.20 ms`. The raw native lane similarly changed
  from `524.0 ms` to `55.0 ms`, consistent with first-use file/signature/page
  cache cost outside the runtime trace.
- In the same diagnostic, VJ native throughput was `34.3k-40.3k req/s`, Node was
  `19.4k-20.3k req/s`, and VJ source was only `571-576 req/s`. Two rounds are
  not competitiveness proof. They isolate the remaining large deficit to the
  source VM/framework dynamic path, while native cold-artifact distribution and
  repeated randomized rounds remain open.

## VJ-ENG-B04 — Improve execution engine depth

### VJ-ENG-B04-T01 — Establish interpreter baseline

- Profile bytecode dispatch, function calls, property access, arrays, strings,
  JSON, allocation, and GC under representative workloads.
- Record the baseline before changing dispatch or object representation.

### B04 interpreter-profile checkpoint — 2026-08-26

- The existing `VjExecProfile` API is now connected to the interpreter's real
  opcode dispatch path. Setting `VJ_VM_EXEC_PROFILE_FILE` enables the profile;
  the normal VM path remains unchanged when it is unset. Reports retain the
  numeric opcode columns and now include mnemonic names plus the complete
  executed-opcode set.
- `make check-vj-vm-profile` passed against the dedicated
  `tests/fixtures/vmExecutionProfileWorkload.vj` workload and recorded
  5,550,520 instructions, entry/function calls, array access, object access,
  string construction, JSON calls, and a real GC workload. The opt-in
  `VJ_VM_STATS_FILE` JSON artifact records VM instruction, allocation, and GC
  counters at the execution boundary, including heap peak, lifetime allocated
  bytes, allocation rate, total/last GC time, and eight GC pause buckets.
- `VJ_VM_ALLOCATION_PROFILE_FILE` now enables the existing rich memory profiler
  at the VM object and auxiliary-buffer allocation boundaries. It records
  allocation sites keyed by VJ function and object/buffer type, and
  `make check-vj-vm-profile` verifies the workload's `transform` and buffer
  sites. Per-cycle pause distributions remain open.
- `VJ_VM_STATS_FILE` now records `process_rss_bytes` from the platform RSS
  provider, and `make check-vj-vm-profile` requires a positive value. This is
  a real process-memory observation, not a heap proxy; fixed-workload budgets
  and Node comparison thresholds remain open for M10.
- `make check-vj-vm-native-parity` now builds the dedicated
  `tests/fixtures/vmNativeParityWorkload.vj` as a native executable and
  compares return code, stdout, and stderr with the VM run. The gate passed;
  this is a focused parity slice, not the complete language parity matrix.
- `make check-vj-vm-native-parity-matrix` passed all 19 fixtures in the
  repository's existing VM/native capability matrix, including imports,
  collections, errors, closures, macros, generics, and FFI boundaries.
- VM opcode timing is now measured at the opt-in dispatch boundary rather than
  being emitted as zero-duration samples. The profile gate verifies non-zero
  timing data; the normal interpreter path still has no timing scope.
- `make check-vj-tier-selection` now verifies opt-in hot-function candidate
  telemetry through `VJ_VM_TIER_PROFILE_FILE`; the `hotStep` fixture crosses
  the 1,000-call threshold. This is selection evidence only: no native/JIT
  tier is selected yet.
- The native backend audit found that `BACKEND_CAP_JIT` was historically
  advertised by the x86 backend without a callable implementation. The false
  capability flag and its test expectation were removed. The first real
  in-process MCJIT slice now installs and executes a native zero-argument
  `i64` function in `test-native-pipeline`, including a call through an
  explicitly registered external symbol. This is foundation evidence only: it
  does not close M08 or M09, because VM hot-function installation, runtime
  symbol ownership integration, broader ABI coverage, and cold/hot benchmarks
  remain open.
- The first VM native-entry ABI slice is now wired through `VjFunction`, the
  host `callValue` path, and the interpreter call boundary. It is deliberately
  strict: only zero-argument, non-variadic, closure-free functions may invoke
  an `int64(void)` entry, while all other calls continue through bytecode.
  `zig build test-cpp20-runtime` passed 3145/3145 after linking the real
  memory, diagnostics, and LLVM backend dependencies; this closes only the
  ABI boundary, not the broader ABI matrix or performance claim.
- `BCModule` now provides an opt-in retained-IR reference backed by explicit
  `IRModule` reference counting. The bytecode owner releases that reference
  safely after the compiler owner is gone, while ordinary emitted artifacts
  remain non-retaining unless the hot-tier owner opts in. `zig build
  test-bytecode` passed 44/44, including the retained-IR lifetime test. This
  closes the IR lifetime primitive only; compilation, VM-owned native entry
  installation, and automatic hot promotion remain open.
- `native_jit_promote_function` now compiles a retained IR module and resolves
  a strict zero-argument native entry without making the codegen layer depend
  on VM object layout. The focused promotion test passed through
  `VJ_TEST_FILTER=native_pipeline_promotes_retained_ir_function zig build
  test-native-pipeline`. The JIT remains explicitly owned by the caller; VM
  ownership and automatic promotion remain open.
- The promotion operation is now part of dynamic LLVM backend ABI v4 and is
  forwarded by the production loader. A stale ABI 3 backend was rejected
  explicitly during verification, then the rebuilt ABI 4 backend passed the
  focused promotion test. This keeps the runtime from calling an incompatible
  function table while the VM-owned automatic tier is still being built.
- The opt-in VM tier now owns its JIT lifetime, retains the IR needed for
  promotion, counts eligible zero-argument closure-free calls, and installs a
  real native entry after `VJ_VM_NATIVE_TIER=1` reaches the 1,000-call
  threshold. `zig build test-cpp20-runtime` passes 3145/3145, including the
  automatic-promotion assertion and post-promotion result check. The test
  target supplies the installed LLVM backend through `VJ_LLVM_BACKEND_PATH`;
  formatter tests remain on the independent `test-vjfmt` lane and are not part
  of this verification.
- The real source-to-cache-to-VM path now preserves the entry IR when the
  native tier is explicitly enabled. A cached graph keeps its dependency
  modules on the normal fast path while rebuilding only the entry module for
  promotion. `make check-vj-native-tier-promotion` passed and observed the
  `nativeTierPromotionWorkload.vj` `hotValue` entry promoted successfully at
  exactly 1,000 calls. The promotion trace is opt-in through
  `VJ_VM_NATIVE_TIER_TRACE_FILE`; each promotion record now includes the
  measured `duration_ms` for the JIT compile/resolve operation. Default runs do
  not open the trace or retain IR.
- The first native-tier perf-lab run now compares the same 100,000-call
  workload with interpreter-only and opt-in native execution. Three local
  samples measured interpreter `381.05/373.78/373.16 ms` and native-tier
  `341.28/340.25/345.18 ms`; every native sample recorded successful promotion
  at 1,000 calls. These are host-local observations, not a release threshold
  or Node comparison, and the benchmark intentionally does not fail merely
  because promotion cost dominates a short workload.
- The cold native-tier path no longer recompiles the entry module after the
  compiler worker has already produced a retained-IR artifact: the in-memory
  worker result is transferred directly into the VM graph. A local one-round
  sample observed promotion duration drop from the earlier 115 ms observation
  to 9.771 ms. A later three-round run recorded promotion durations of
  `144.075/10.546/10.081 ms` and interpreter/native total times of
  `459.020/489.763`, `391.007/358.304`, and `391.289/355.160 ms`; the first
  round still includes one-time LLVM/JIT initialization. These are host-local
  samples only; cache-hit entry preparation, repeated cross-runtime
  measurements, and a release-safe cold-start policy remain open.
- The promotion trace now separates one sample's `23.482 ms` total into
  `jit_create_ms=14.454` and `module_compile_ms=9.020`. This confirms that
  first-use JIT/backend context creation is a distinct cost center from IR
  translation and optimization; it remains an optimization target rather than
  a reason to move the cost into default startup.
- Native-tier promotion telemetry now records a structured `failure_reason`
  alongside `success`: `missing_retained_ir`, `tier_state_alloc_failed`,
  `jit_create_failed`, `module_compile_failed`, or
  `module_state_alloc_failed` (and `none` on success). This makes failed
  opt-in promotion diagnosable without changing
  the default interpreter path. `zig build test-cpp20-runtime` passed
  3145/3145 and `make check-vj-native-tier-promotion` passed; formatter was
  not run because it remains an independent lane.
- The native-tier benchmark now has separate cold-start and hot-workload
  fixtures. A one-round mixed run completed with cold interpreter/native
  samples of `170.944/110.094 ms` and hot interpreter/native samples of
  `409.013/987.360 ms`; the hot run recorded a successful promotion, with
  `193.187 ms` promotion cost including `146.832 ms` JIT creation and
  `45.992 ms` module compilation. This makes the first-use cost visible and
  prevents an unqualified speedup claim; repeated samples, amortized
  steady-state-only measurements, and Node comparison remain open.
- The native LLVM call lowering no longer emits an argument-root scope for
  direct calls whose arguments are statically primitive or string values. The
  scope remains for `Any`, array, and struct arguments, preserving aggregate
  lifetime protection while removing the per-call alloca/interop/lock path for
  scalar-heavy calls. `zig build` and `zig build test-native-pipeline
  --summary line` passed (272/272). A one-round 30-request c1 HTTP smoke also
  passed for Node, VJ source, and VJ native with graceful shutdown; the native
  sample measured 338.2 req/s and p95 4.24 ms. This is a local noisy sample,
  not a stable Node-comparability claim; repeated benchmark rounds and broader
  aggregate/HTTP coverage remain open.
- The native JSON stringify path now serializes a JSON wrapper's owned yyjson
  tree directly when it has no VJ-side dynamic fields; wrappers with dynamic
  fields retain the clone-and-merge path. The full native pipeline remained
  green at 272/272 after this change. A matching 30-request c1 smoke completed
  successfully for all runtimes; native measured 339.3 req/s and p95 4.20 ms.
  The small sample is within local run variance, so it is recorded as a
  path-level optimization and correctness evidence, not as a claimed speedup.
- A direct cache-preparation rehearsal confirms the development VM's warm path
  is distinct from cold compilation: `--prepare-module-cache` reused all 28
  module artifacts, and a subsequent real `vj run` reported a cache hit with
  27 dependency initializers, about 360 ms cache-load time, and about 460 ms
  total time to the listener. The same Node smoke reached readiness in about
  89 ms. This closes the evidence gap between compile cost and cached graph
  startup; bytecode graph loading/initializer overhead remains an open
  optimization target.
- The cache-hit loader now executes the linked entry artifact as one VM module:
  it no longer reopens all 28 per-module bytecode files or rediscovers their
  initializers after the manifest has validated them. A real cached Express
  run reported 27 embedded dependency initializers, loaded the linked artifact
  in `28.54 ms`, and reached the listener successfully. `zig build
  test-native-pipeline --summary line` remained green at `272/272`. This is a
  measured loading-path improvement and correctness evidence; it is not yet a
  complete cold/warm Node comparison.

### B05 native dispatch validation checkpoint — 2026-08-26

- [x] Reduce duplicate transport-event work in `createRequest` and
  `dispatchRequestCore`: after the object-root guard, use direct JSON getters
  for the known transport object contract; construct the access-log context
  from the normalized request without re-reading method/URI, while preserving
  the original request-start timestamp.
  - Evidence: `zig build test-w15-backend --summary line` passed with `60
    total, 61 passed, 0 failed`; `zig build test-native-pipeline --summary
    line` passed `272/272`; one real HTTP smoke passed 30/30 for Node, VJ
    source, and VJ native, with native `534.8 req/s` and `2.44 ms` p95.
  - The HTTP result is recorded as a small path/correctness sample only; no
    stable Node competitiveness claim is made.

- [x] Remove the second allocation/copy at the libhv pending-request dequeue:
  queue entries now own VJ-heap transport fields and move those buffers into
  the existing `VjPendingRequest` ABI; unconsumed queue entries release their
  fields on destruction.
  - Evidence: `zig build test-native-pipeline --summary line` passed `272/272`;
    a fresh real HTTP smoke passed 30/30 for Node, VJ source, and VJ native,
    with native `536.7 req/s`, `2.47 ms` p95, and graceful shutdown.
  - No thread-count or response-writer ownership change was made; multi-core
    scaling remains an open task.

- [x] Avoid repeated header-derived lookups for the common empty-header
  request: `createRequest` keeps the existing defaults and enters cookie,
  hostname, protocol, and forwarded-IP extraction only when headers exist.
  Header-bearing request semantics remain covered by the existing Express
  request contracts.
  - Evidence: `zig build test-w15-backend --summary line` passed with `60
    total, 61 passed, 0 failed`; `zig build test-native-pipeline --summary
    line` passed `272/272`; a fresh HTTP smoke passed 30/30 for Node, VJ
    source, and VJ native, with native `553.5 req/s`, `2.38 ms` p95, and
    graceful shutdown.

- Native callable validation now caches the result of the platform executable
  region/symbol probe per function address in thread-local process state. This
  removes repeated Mach/Linux validation work from the native `tryCallN`
  boundary without changing callable acceptance or error handling.
- The same native dispatch boundary now caches normalized symbol names and ABI
  signatures by callable address, avoiding repeated `dladdr`/metadata symbol
  resolution for stable native handlers while retaining dynamic named-handler
  lookup semantics.
- `zig build` and `zig build test-native-pipeline --summary line` passed; the
  latter remained `272/272`. A two-round 50-request/concurrency-one HTTP smoke
  completed successfully for Node, VJ source, and VJ native. Native measured
  `274.5-280.2 req/s` with `3.49-5.56 ms` p95; this is a correctness/path
  measurement only because the sample is noisy and does not establish a
  statistically significant speedup. A follow-up one-round sample measured
  `278.1 req/s` with `5.56 ms` p95; the optimization remains correctness and
  reduced-resolution-work evidence until a repeated benchmark shows a stable
  performance effect.
- A real macOS `sample` capture during a 15-second, eight-worker native HTTP
  load recorded `7,664` main-thread samples: about `3,964` were in the libhv
  poll path and about `1,168` entered `dispatchRequestCore`. The visible busy
  path was dominated by `Response`/`Request` field writes, `sendJsonPayload`,
  and native argument-root management; router matching was not the dominant
  sampled frame. This promotes object construction/response transport to the
  next B05 optimization target and keeps router specialization evidence-based.
- The response-construction target now has a root-cause reduction: parsed
  requests use `createResponseForRequest` to reset the native response and build
  one response directly, while matched-route dispatch reuses that base response
  instead of constructing a throwaway request/response pair. `zig build`,
  `zig build test-w15-backend --summary line` (`60 total, 61 passed, 0 failed`),
  and `zig build test-native-pipeline --summary line` (`272/272`) passed after
  the change. A one-round 50-request/concurrency-one sample measured VJ native
  at `429.4 req/s` and `3.34 ms` p95; this is a local path signal only and does
  not establish a stable improvement or Node competitiveness.
- Application-level CORS/security/CSP headers and the admin no-cache header are
  now precomputed when an `App` is created or rebuilt. The request path reuses
  those strings and only applies the path-specific admin header, eliminating
  repeated JSON setting reads and header-string assembly for every request.
  The same W15 and native-pipeline gates passed (`60/61` and `272/272`);
  formatter was not run because it remains an independent lane.
- A follow-up one-round 50-request/concurrency-one sample completed with no
  failures: VJ source reached `431.3 req/s` at `3.33 ms` p95 and VJ native
  reached `432.5 req/s` at `3.43 ms` p95. The native result is close to the
  preceding single-round sample (`429.4 req/s`, `3.34 ms` p95), so this change
  is validated as a low-risk path reduction but not as a statistically proven
  throughput gain. The benchmark also exposed source cold startup at about
  `7.63 s` and native startup at about `1.10 s`; startup and Node parity remain
  open gates.
- The route dispatch path also had a duplicate application of the already
  populated app-level header set. The second `responseWithHeaderLines` pass was
  removed, and `testAppDefaultHeadersContract.vj` now asserts that a security
  header occurs exactly once. W15 backend verification passed again (`60 total,
  61 passed, 0 failed`); this is a correctness and duplicate-work fix, with a
  fresh multi-round performance measurement still required.
- `sendJsonPayload` header assembly now walks the existing object keys and reads
  their text values directly instead of materializing a second `[StringField]`
  aggregate for every response. The direct VM execution of
  `testAppDefaultHeadersContract.vj` passed, as did the W15 backend batch
  (`60 total, 61 passed, 0 failed`). Native HTTP performance impact remains
  unclaimed until a repeated benchmark isolates this change.
- A three-round 100-request/concurrency-one Node/VJ HTTP comparison completed
  with zero request failures. Node readiness was `85.8-88.3 ms`; VJ source was
  `7,658 ms` on the first cold-cache process and `135.9-138.8 ms` after cache
  reuse; VJ native was `1,104 ms` on its first process and `56.4-57.1 ms` on
  the following processes. Source throughput was `430.3` cold and
  `460.0-461.4 req/s` warm; native throughput was `302.7-307.2 req/s`, with
  `5.28-5.75 ms` p95. This separates first-process/page-cache effects from
  steady process startup, but VJ still trails Node's local `6,895-8,305 req/s`
  single-client sample; a ReleaseFast, repeated, concurrency matrix remains
  required.
- The common two-argument `std.dispatch.tryCall2` path now uses a fixed-arity
  `_call_fn2` native/VM ABI instead of the variadic `_call_fn` boundary. The
  callable validation, failure snapshot, and aggregate argument lifetime rules
  remain shared with the general dispatch path. The existing direct-dispatch
  contract exercises success, exception, non-callable, null, and reassigned
  response state; `zig build`, W15 backend, and native pipeline passed after the
  change. Formatter validation was not invoked because it remains an explicit
  independent lane.
- The three- and four-argument `std.dispatch.tryCall3`/`tryCall4` paths now use
  fixed-arity `_call_fn3`/`_call_fn4` native/VM ABIs. This covers the hot
  middleware, error-middleware, and parameter-handler callback shapes while
  leaving `tryCall0/1/5/6/7` on the general dispatch ABI. The new contracts are
  registered consistently in semantic ownership, IR intrinsic selection, LLVM
  declarations/lowering, VM dispatch, and native runtime interop. The native
  pipeline passed `272/272`; W15 passed `60 total, 61 passed, 0 failed`; a
  real listener smoke with `120` mixed requests, JSON bodies, keep-alive reuse,
  and graceful shutdown passed for Node, VJ source, and VJ native. This is an
  ABI-path closure and correctness result; throughput competitiveness remains
  open.
- The same mixed run now captures `VJ_VM_STATS_FILE`: the cold fixture used
  `39,845,888/39,829,504` RSS bytes (interpreter/native), while the hot
  workload used `40,878,080/74,727,424` RSS bytes. Heap bytes remained about
  `119 KB` in both hot runs and no GC occurred in this fixture. The native RSS
  increase is therefore a real measured cost of the in-process LLVM tier, not
  a heap-allocation claim; memory budgets and a Node baseline remain open.
- After rebuilding the CLI artifact, the native trace produced the first real
  `steady_state` sample: 100,000 native calls took `234.341 ms`, or about
  `426,728 calls/s`. The benchmark now fails if this positive sample is absent,
  while the sample remains fixture-specific and is not yet a Node comparison.
- A three-round run now produces repeatable post-promotion samples of
  `227.469/229.334/229.813 ms` for 100,000 native calls (about
  `435,136–439,620 calls/s`). The corresponding full hot-workload native
  samples were `817.127/681.474/688.438 ms`, versus interpreter samples of
  `797.039/789.591/788.492 ms`; the first native round includes one-time JIT
  initialization. Cold native samples were `101.230/100.673/100.756 ms`,
  while the cold interpreter's first sample was an outlier at `185.065 ms`
  followed by `103.416/101.039 ms`. This is stronger local evidence, but not
  yet a cross-runtime or memory-budget gate.
- The benchmark now includes a local Node `v24.14.1` reference fixture with
  the same cold/hot loop shape. Three process-level Node samples were
  `21.903/22.130/22.687 ms` cold and `23.386/22.402/22.271 ms` hot, with RSS
  around `46.0 MB` cold and `50.4–50.6 MB` hot. VJ's source-runner samples
  were `101.397–105.905 ms` cold after warmup and `681.145–687.420 ms` hot
  native tier, with roughly `74.7 MB` hot RSS. This exposes the current
  source-runner gap; it is not yet a fair packaged-artifact comparison because
  Node is launched from JavaScript while VJ still performs source/module work.
- The benchmark now also builds each VJ fixture once as a linked `.vjbc` and
  runs the packaged artifact repeatedly. One local sample measured packaged
  VJ at `63.755 ms` cold and `695.788 ms` hot, with RSS of `33,423,360` and
  `33,472,512` bytes respectively. This is faster and smaller than the source
  runner, but still behind the Node reference; the hot artifact remains a
  bytecode VM path and does not yet use a persisted native snapshot or a
  release-optimized native application artifact.
- The HTTP harness now also builds `benchmarks/http/vjExpressBenchmarkServer.vj`
  once as a native executable with an explicit `--opt` level (default `--opt 2`)
  and runs that artifact in the same Node/source comparison loop. A one-round smoke run (20 requests, concurrency 2) recorded
  Node `5,646.7 req/s` at `0.998 ms` p95, VJ source `266.5 req/s` at
  `9.912 ms` p95, and VJ native `104.8 req/s` at `29.731 ms` p95; all three
  exited gracefully after the native signal-handler fix. This proves the AOT
  harness and lifecycle path, not competitiveness. A follow-up concurrency-one
  calibration with `--opt 2` measured VJ native at `82.6 req/s` and `19.820 ms`
  p95; optimization level did not materially change this result, so the
  remaining cost is in the request/dispatch path rather than only LLVM codegen.
- Native request sampling identified repeated full header-object materialization
  in `request.createRequest -> headerValue -> json.objectStringFields`. The
  transport now normalizes inbound header names to lowercase and the common
  accessor uses direct object lookup, retaining a case-insensitive fallback for
  manually constructed objects. A repeated 30-request/concurrency-one smoke
  measured native `98.4 req/s` at `16.382 ms` p95 after the fix. This is a
  local before/after indication, not a competitiveness claim; the full 400-request
  multi-round workload plus independent transport/routing analysis remain open.
- The response path also used `objectStringFields` merely to detect whether
  custom headers existed. `json.objectKeyCount` now uses a direct native/VM
  object-size builtin, avoiding temporary key arrays for the empty-header case.
  The same 30-request/concurrency-one native smoke then measured `103.9 req/s`
  at `15.584 ms` p95. Response serialization and larger custom-header cases
  still require dedicated workload coverage.
- A follow-up native sample showed that missing optional headers still entered
  the case-insensitive `objectStringFields` fallback even after transport
  normalization. The internal `createRequest` path now uses a dedicated
  lowercase transport-header accessor; the public `getHeader` path retains the
  case-insensitive fallback for manually constructed request objects. The
  100-request/concurrency-one smoke then measured native `173.2 req/s` at
  `9.502 ms` p95 and source `421.3 req/s` at `3.386 ms` p95. These are local
  observations with significant run-to-run variance, not a competitiveness
  claim; a repeated multi-round transport benchmark and protocol coverage are
  still required.
- A ReleaseFast three-round, 100-request/concurrency-one comparison completed
  with zero failures for Node, VJ source, and the native executable. Node
  throughput was `6,720-8,383 req/s`; cached VJ source was `1,820-3,142
  req/s`; VJ native was `1,662-2,166 req/s`, with native p95 latency
  `0.61-0.94 ms` and readiness `28.2-472.5 ms` after the first build. This is
  a valid optimized baseline and is materially above the earlier Debug native
  sample, but it remains below Node and does not close M12. The native AOT
  release path also requires target-matched vendor archives in the same
  artifact namespace; a clean ReleaseFast namespace failed before those
  archives were staged, then passed after the explicit vendor-archive lane
  completed. The release prerequisite should remain part of the candidate
  artifact contract.
- A ReleaseFast three-round, 400-request/concurrency-16 comparison completed
  with zero failures. Node reached `22,878-25,075 req/s` at `0.44-1.45 ms`
  p95; cached VJ source reached `3,957-4,237 req/s` at `4.02-4.29 ms` p95;
  VJ native reached only `1,214-1,240 req/s` at `20.06-20.80 ms` p95. Native
  readiness was `29.5-941.1 ms` after the first process. The native result
  does not scale with concurrency because the current backend queues work for
  one VJ owner thread (`HttpServer::setThreadNum(1)` plus main-thread VJ
  dispatch); this promotes owner-thread scheduling/batching and event-loop
  handoff to the next root-cause task rather than another compiler-only
  optimization. The report is retained at
  `/tmp/vj-node-http-releasefast-c16-20260826.json`.
- A bounded owner-thread request-drain experiment was rejected: low-concurrency
  smoke passed, but concurrency 16 produced client timeouts under the existing
  `HttpResponseWriter` lifecycle. The change was reverted and the stable
  single-event poll contract was reverified by the native pipeline. Future
  batching must first define native queue/response ownership and completion
  semantics; it must not be implemented as a VJ-loop-only drain.
- Native executable validation initially failed because direct CLI invocation
  did not export `VJ_ARTIFACT_ROOT`; the linker therefore could not find the
  target-matched vendor archive even though it was beside the installed CLI.
  The resolver now derives `../vendor/<target>/...` from `bin/vj` itself.
  Without `VJ_ARTIFACT_ROOT`, the hot fixture builds successfully and its
  native executable runs in about `0.13 s` on this host, versus roughly
  `0.70 s` for the linked bytecode artifact and `0.023 s` for Node. The native
  path is now runnable; its generated entry now installs the shared runtime
  shutdown handlers and emits process/runtime/listener startup trace events.
- The dynamic in-process tier now uses LLVM O1 rather than O2. A fresh
  one-round comparison reduced promotion from `170.541 ms` to `12.535 ms` and
  the native-tier hot workload from `846.664 ms` to `687.037 ms`; steady-state
  remained about `440,580 calls/s`, and cold-start time remained about `103.5
  ms`. This is a latency improvement for dynamic promotion, not proof of Node
  parity or completion of the tier batch.

### VJ-ENG-B04-T02 — Add measured tiered execution

- Implement or complete a low-overhead hot-function tier that can specialize
  stable VJ call and object shapes.
- Preserve fast interpreter startup and prove VM/native result parity.
- The initial opt-in zero-argument tier is implemented. Promotion cost,
  broader callable shapes, and a mixed cold/hot benchmark remain open before
  this batch can close; failed promotions now emit structured reasons in the
  opt-in trace.

### B04 bytecode-linear baseline checkpoint — 2026-08-28

- [x] Add the first NDVJ-10 compiler slice: a validated bytecode control-flow walk,
  no LLVM or compiler IR, W^X executable memory, and native emitters for
  arm64/x86_64 macOS/Linux. Primitive constants, local loads/stores, and return
  are emitted directly; guarded arithmetic and comparisons use shared semantic
  builtins. The frame uses the same `VjValue` slot layout and reuses the VM
  value-stack window for interpreter-originated calls.
- [x] Add a real-source gate and isolated benchmarks. `make
  check-vj-baseline-tier` observes `increment`, `branchValue`, and `loopValue`
  compiling at 32 calls, executing their machine code, and recording no
  bailout. `zig build test-vm --summary all` passes `87/87` on arm64 macOS and
  in a clean ephemeral x86_64 Linux container, including direct execution of
  the control-flow machine-code test on both emitters.
- [x] Emit guarded 48-bit integer addition directly on arm64 and x86_64 and
  cache the slot base and stack top in registers across direct opcodes. The
  focused test proves the direct increment contains zero shared-builtin calls
  and fails closed without mutating arguments for non-integer or boxed-range
  results. VM tests pass `87/87` on arm64 macOS and a clean ephemeral x86_64
  Linux container; the current C++20 runtime suite passes `3478/3478`, and the
  native pipeline passes `273/273`.
- [x] Diagnose the misleading first ReleaseFast result at its root. Baseline
  telemetry proved every compiled call bailed out because the embedded
  `VjCallStack.max_depth` was never initialized; the interpreter push path had
  bypassed this invariant and hidden it. Stack initialization and both push
  paths now share the same limit, and bailout restores original arguments
  before interpreter retry. The prior `1.005x` result is invalid and superseded.
- [x] Lower validated forward branches and negative backedges, propagate
  operand-stack depths and primitive kinds across control-flow merges, and emit
  all six guarded integer comparisons directly on arm64/x86_64. The corrected
  15-pair ReleaseFast leaf benchmark measured `709.142 ms` interpreter versus
  `447.854 ms` baseline (`1.579x` paired median); the real-backedge workload
  measured `484.516 ms` versus `45.549 ms` (`10.661x` paired median).
- [x] Emit guarded integer subtraction directly on both baseline emitters and
  prove success plus boxed-range bailout without argument mutation.
- [x] Add exact bytecode-PC checkpoints and resumable deoptimization to the
  interpreter-compatible frame. Guard failure preserves completed local writes,
  resumes at the failing opcode, and is reported separately from a bailout.
  The boxed-range integration test observes one deopt, no bailout, and the exact
  full-width integer result instead of restarting the function.
- [x] Lower `BC_CALL_W` through the indexed module closure table after resumable
  deoptimization. Runtime call errors use a tri-state tier result and cannot
  re-enter the callee from bytecode offset zero. VM tests pass `90/90` on arm64
  macOS and x86_64 Linux; `zig build`, C++20 runtime `3483/3483`, native pipeline
  `273/273`, and `make check-vj-baseline-tier` pass.
- [x] Replace the generic dynamic `BC_CALL` fallback with guarded tier-to-tier
  dispatch. A measured C++ helper experiment increased
  compiled Express functions from 5 to 48 but reduced the single-round c16/300
  source result from about `3,549` to `2,630-2,695 req/s`; it was removed rather
  than retained as false progress. The retained implementation calls an already
  installed baseline/native closure directly and otherwise deoptimizes before
  the call. Synchronous `VjNative` targets use a narrow arity/context/error fast
  path; task activations capable of `await` park deopt before invoking them.
  Tests prove no duplicate side effects. VM tests pass `92/92` on arm64 macOS
  and x86_64 Linux; C++20 runtime passes `3427/3427`, native pipeline passes
  `273/273`, and the baseline source gate passes.
- [ ] Add managed string/object operations and callsite feedback. A five-round
  c16/300 trace after the guarded call work recorded 240 compilations, 235 full
  executions, and only 15 deoptimizations, but still rejected 165 functions at
  `S_NEW` and 130 at `O_GET` (counts include five fresh server processes). The
  comparable source mean was `5,367 req/s`; repeated on/off samples were noisy
  around `5.0-5.4k req/s`, so no throughput win is claimed yet. Shared,
  GC-rooted module string materialization now removes `S_NEW` as a rejection
  reason and passes VM tests `93/93`, but a fresh c16/300 run still did not
  establish a throughput gain. The
  post-checkpoint leaf benchmark remains
  `731.108 ms` interpreter versus `536.520 ms` baseline (`1.382x` paired median).
  The earlier `10.661x` backedge result predates per-guard checkpoints and is
  historical, not the current product result. Object access, string creation,
  exception/debugger/profiler parity, managed rooting, and the HTTP gate remain.

#### Baseline continuity correction — 2026-08-28

- Rejection count is no longer accepted as the primary optimization priority.
  Eliminating `S_NEW` increased compilable coverage without closing the
  end-to-end Express gap, which falsifies the assumption that the most frequent
  rejection is necessarily the largest wall-time cost.
- A five-second macOS `sample` capture of the real ReleaseFast source Express
  server under sustained c16 routed traffic recorded 3,723 main-thread samples.
  3,631 were inside `vj_vm_invoke_native_tier_impl`; the dominant stack then
  re-entered `vj_interpret`, `vj_dispatch_hook_default`,
  `call_direct_function`, `baseline_call_value`, `vj_vm_call_value_impl`, and
  another `vj_interpret` activation. The current tier therefore creates
  machine-code islands separated by repeated VM frame and dispatch transitions,
  rather than one continuous optimized handler region.
- `BC_O_GET` remains useful correctness/coverage work, but it is not the next
  throughput task merely because it is the largest remaining rejection bucket.
  The next performance task must remove the recursive tier/interpreter boundary
  for a stable hot call graph, then add shape/callsite specialization inside
  that continuous region. Benchmark-only profiler overhead reduced the sampled
  run and is not used as a throughput result; only the stack attribution is
  retained.
- Direct guarded `O_GET` plus full VJ truthiness for `LOG_NOT` confirmed that
  compilation coverage alone does not guarantee throughput: compiled functions
  increased while newly admitted functions still deoptimized. A semantic audit
  then found that `BC_CMP_EQ`/`BC_CMP_NE` were incorrectly emitted as
  integer-only comparisons even though VJ equality is generic. They now use a
  narrow generic equality builtin while preserving the baseline frame.
- The RED/GREEN generic-value regression proves zero equality deoptimizations;
  VM tests pass `97/97` on macOS arm64 and Linux x86_64. On the same three-round
  c16/300 diagnostic, VJ source moved from `5,344.7` to `6,245.5 req/s` against
  Node at `16,381.1 req/s`. First deopt records fell from 93 to 45 and completed
  baseline executions rose from 282 to 321. This adjacent sample is diagnostic,
  not a promotion result.
- Opcode-aware trace attribution reports all 15 remaining first deoptimizations
  in one real process as `guard_failure_call`. The active child is now callsite
  feedback plus a stable cross-function bridge that preserves the baseline
  caller frame. `O_NEW`/`A_NEW` coverage follows this continuity work.
- [x] Close the next semantic coverage slice with shared interpreter/baseline
  implementations for object field expansion, runtime type identity, cold
  throw edges, and indexed array/string reads. VM tests pass `106/106` on both
  macOS arm64 and Linux x86_64. The three-process trace reports 363 compiled
  and 363 executed functions, no deoptimizations, and only three
  `unsupported_store_global` rejections.
- [x] Replace per-slot child-frame pushes with one capacity reservation and one
  initialization pass. A sustained c16 `/health` sample moved from `15,817.0`
  to `18,799.4 req/s`, while top-stack `vj_stack_push` samples fell from 315 to
  22. Already-installed baseline callees also skip the higher native-tier
  controller only when that tier is disabled, preserving promotion feedback.
- [ ] Implement the complete lightweight baseline-to-baseline child-frame ABI:
  reuse caller-owned slots and frame metadata without external-call stack
  reconstruction, retain exact deopt/error/debugger semantics, and prove the
  result with call-tree attribution rather than rejection counts.
- [x] Publish the first baseline child-entry contract from an existing caller
  frame and expose an execution counter. The adjacent c16/3000 source means
  were `15,079.9` before and `15,140.7 req/s` after, which is noise rather than
  performance credit. Full child-frame reuse remains open because calls still
  push a complete `VjCallFrame` and cross boxed/shared builtin boundaries.
- [x] Replace repeated global-name hashing with VM-owned generation-checked
  binding slots for both interpreter and baseline loads/stores. Global-table
  growth invalidates cached slots by generation; baseline `STORE_GLOBAL` is
  supported and the three-process trace records 363 compiled executions, no
  deoptimizations, and only three `unsupported_closure_new` rejections.
- [x] Replace the per-object `std::unordered_set` ownership registry with a
  contiguous open-addressed exact-pointer index. A real five-second listener
  sample attributed 248 flat samples to hash-node insertion before the change.
  Tombstone pressure now rebuilds in place instead of causing unbounded table
  growth. The focused growth/collection regression is included in the VM suite.
- [x] Stop re-entering the promotion controller for an already validated
  baseline child plan. A monomorphic call site now performs the identity/code
  validation once, then enters the installed child without repeating hotness
  feedback, compilation admission, or promotion checks. Argument placement,
  deoptimization, error, debugger, and interpreter fallback paths remain
  unchanged. `make check-vj-baseline-tier` passes; the full VM command still
  stops at the pre-existing allocation-baseline assertion in
  `tests/vm/test_vm.cpp:733`. This removes one tier-crossing overhead, but is
  not yet the complete continuous managed-region tier.
- [x] Run a controlled diagnostic A/B for that boundary. Three c16/3000
  rounds measured VJ source at `16,162 req/s` with validated child plans and
  `15,389 req/s` with `VJ_VM_BASELINE_CHILD_PLANS=0` (an apparent `+5.0%`).
  The Node control moved from `35,079` to `33,733 req/s` between the two
  process groups, so this is positive but noisy evidence and receives no
  stable product-performance credit. Randomized same-machine repetitions and
  the complete child-frame/managed-region path remain open.
- [ ] Promote the benchmark truth lane to separate smoke, cold/warm startup,
  and steady-state workloads. The latest valid c16/3000 three-round shape is
  Node `37,803.2`, VJ source `17,240.3`, VJ native `51,836.2`, Node raw
  `53,827.2`, and VJ raw `60,654.0 req/s`; c16/300 remains smoke-only evidence.

The formatter remains an independent lane and is not part of these checks.

### VJ-ENG-B04-T03 — Bound startup memory and GC cost

- Separate runtime initialization, module graph memory, heap allocation, and
  steady-state application memory.
- Add RSS, heap, allocation, and GC pause budgets to the benchmark gate.

Implementation checkpoint 2026-08-29: public allocation observation now has a
process-wide live byte total and object chain for the no-current-VM boundary,
while each VM retains its own GC ownership list and counters. Auxiliary array,
object-field, and closure storage is included in the same accounting unit.
The observation chain is protected independently for concurrent VM teardown;
it is not used as a GC ownership list. `test-cpp20-runtime` passes `7658/7658`
after this correction. This closes an accounting/concurrency correctness
slice only; memory budgets and steady-state GC evidence remain open.

## VJ-ENG-B05 — Close HTTP and Express execution gaps

### VJ-ENG-B05-T01 — Benchmark and harden the libhv transport path

- Measure accept, keep-alive, parser, body read, response write, concurrency,
  and shutdown behavior independently of VJ routing.
- Add equivalent Node HTTP workload results and protocol conformance tests.
- Cover streaming and chunked bodies, keep-alive, aborts, timeouts, size
  limits, slow clients, slow consumers, and response-write backpressure.

### VJ-ENG-B05-T01A — Establish the async/event-loop and worker contract

- Document which operations are non-blocking, how callbacks/promises resume,
  how cancellation and deadlines propagate, and how scheduler fairness is
  protected from CPU-heavy handlers.
- Add event-loop lag, starvation, overload, and CPU-bound isolation tests.
- Define a worker-pool or equivalent offload path for expensive work, including
  queue limits, shutdown, failure propagation, and observability.

#### Root-cause implementation order (2026-08-27)

The next HTTP work must close the execution boundary in this order. These are
implementation tasks, not benchmark labels; a task cannot be closed by a
transport-only optimization or by changing `setThreadNum`.

- [ ] **B05-T01A-R1 — Define owner-local RequestFrame/ResponseSink ABI.**
  Separate listener handles, one-shot request frames, and terminal completion
  records. Specify shape identity, borrowed transport slices, managed-value
  promotion, cancellation, deadlines, and exactly-once response completion.

  **Contract checkpoint (2026-08-27):**
  `include/vj/runtime/vj_http_execution_frame.hpp` now provides the move-only
  frame and atomic exactly-once response sink. `zig build test-cpp20-runtime`
  passed `3205/3205` with frame-release and commit/cancel state tests. The
  transport adapter and Express integration remain open; this item is not
  complete until the existing pending-request ownership is transferred into
  the frame and abort/timeout/shutdown behavior is verified on a real listener.
- [ ] **B05-T01A-R2 — Route the maintained Express graph through the frame ABI.**
  Compile/install a fixed route entry that invokes the handler against the
  frame and response sink without first constructing the public Request and
  Response aggregates. Preserve middleware order, async resume, errors, and
  HEAD/streaming behavior.

  **IR-effect foundation checkpoint (2026-08-28):** the owning `std/net`
  builtin contract now records request-frame reads and terminal response
  writes. The IR builder transfers those facts to `IRCallData`; all other
  builtin calls remain `Unknown` and therefore ineligible for region lowering.
  `zig build test-w15-midend -Doptimize=Debug` passed 70 tests / 140
  assertions, including a parser → semantic → IR regression in the private
  `std/net` owner context. This is deliberately not R2 completion: no ordinary
  Express handler is lowered yet, no wrapper summaries exist, and no request
  throughput credit is claimed.
- [ ] **B05-T01A-R3 — Add request-region allocation and escape promotion.**
  Allocate request-local values in a bounded region, promote only returned,
  stored, or async-captured values, and expose allocation/promotion counters.
- [ ] **B05-T01A-R4 — Add per-worker owner loops after R1-R3.** Use explicit
  owned transfer records and bounded MPSC queues; prove writer access,
  overload, cancellation, worker failure/restart, and graceful shutdown.
- [ ] **B05-T01A-R5 — Apply feedback-directed tiering to the frame entry.**
  Collect call-target and frame-shape feedback at the real route call site,
  install a compatible native tier, and deopt to the frame baseline on a miss.

  **Initial route-entry feedback checkpoint (2026-08-30):** the integrated
  listener now has an opt-in `VJ_NATIVE_HTTP_FEEDBACK_TIER=1` controller for
  compiler-verified, no-parameter frame sidecars. Those routes begin on the
  aggregate baseline, count real listener invocations, and promote to the
  frame/sink entry at `VJ_NATIVE_HTTP_FEEDBACK_THRESHOLD` (default `32`), with
  an observable tier-up trace. Tail-parameter sidecars are deliberately not
  delayed because their current aggregate fallback does not reconstruct the
  matched binding; preserving semantics takes precedence over a false tier
  result. The real JSON-shape listener checker passes both default and
  threshold-4 feedback modes. This is a route-entry mechanism checkpoint, not
  R5 completion: frame-shape feedback, deoptimization on a miss, ordinary
  handler lowering coverage, and full Express middleware/async behavior remain
  open.

R1-R3 are the critical path for the current approximately 2.2 ms dispatch
interval. R4 is not allowed to hide an unsafe or allocation-heavy request ABI,
and R5 is not considered Express promotion if it only promotes the existing
generic `Request`/`Response` aggregate path.
- [x] Replace the HTTP poll string round-trip with a versioned structured event
  path only after the VM/native JSON-handle ownership contract is specified.
  Phase one is complete: `_net_server_poll_value` returns a managed JSON
  object in VM/native and Express consumes it. The remaining phase is to
  complete transport-record versioning and concurrency ownership. The original evidence identified
  `serverPoll -> JSON stringify -> parseObject -> createRequest` as the
  serialized owner-thread boundary. The structured path now removes both the
  VJ `parseObject` leg and backend event serialization for
  `_net_server_poll_value`, while preserving WebSocket events, body staging,
  response-reset semantics, VM/native parity, and clean shutdown. The legacy
  string API remains available for compatibility.
- [x] Remove backend event JSON serialization from the structured poll path;
  construct the managed JSON object directly from the dequeued request and
  release all request-owned fields after conversion.
- [x] Version the native/VM structured transport record and prove explicit
  cross-thread ownership, with no borrowed data surviving the poll call.
  `VjPendingRequest` ABI version 1 carries owned-field and staged-body flags;
  VM/native validate them before conversion and release every transferred
  field after conversion or rejection. Concurrency-16 scheduler ownership is
  covered by the next listener proof, not this contract item.
- [x] Prove the structured event path with a real listener benchmark at
  concurrency 1 and 16, including request correctness, keep-alive, body
  handling, response ownership, and no forced shutdown. Do not treat changing
  libhv `setThreadNum` alone as completion: VJ dispatch remains single-owner
  until a scheduler/worker ownership design is implemented and verified.
  `run_node_vj_http_benchmark.sh` now mixes `GET /health`, `GET /api/items/42`,
  and `POST /api/echo` with strict response-body assertions and a per-round
  keep-alive agent. The real c1 gate completed 30/30 with socket reuse `30`,
  and the c16 gate completed 400/400 with socket reuse `385`; Node, VJ source,
  and VJ native all exited cleanly with `shutdownForced=false` under
  `BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1`. This closes structured listener
  correctness, not multi-core scheduler scaling.
- [ ] Replace eager Request materialization with a bounded lazy RequestFrame.
  The runtime now owns a loader, destroy callback, and loaded bitmap for a
  typed dynamic object; `VJ_NATIVE_LAZY_REQUEST=1` transfers the pending
  transport record into that object and materializes fields on demand. A real
  100-request/c16 Debug sample completed with keep-alive reuse `85` and
  graceful shutdown; native measured `973.5 req/s` / `22.84 ms` p95 versus
  `941.3 req/s` / `24.54 ms` p95 without the probe. This remains opt-in until
  repeated rounds and ownership stress tests are complete. A subsequent
  400-request/c16 stress measured `367.6` and `368.1 req/s` across two lazy
  rounds; a profiled lazy/non-lazy comparison measured `371.0` versus `366.3
  req/s`, with the same `~2.2 ms` dispatch interval. The 100-request result is
  therefore not reproducible and no throughput gain is claimed.

  After the R1 frame ownership transfer, a matched 100-request/c16 comparison
  measured the opt-in lazy path at `517.9 req/s` / `71.18 ms` p95 versus
  `913.9 req/s` / `23.53 ms` p95 without lazy materialization. All requests
  completed and shutdown was graceful. This initially appeared to be a
  regression, but it is not attributed to the loader without repeated phase
  evidence. Keep the feature opt-in and do not mark this task complete.

  A sequential profiled rerun of the same 100-request/c16 workload measured
  `dispatch_avg_ms=0.852` with lazy enabled and `0.864` without it; reply
  phases were equivalent and both runs were graceful. The earlier unprofiled
  throughput spread is therefore not attributed to the frame without repeated
  evidence. Lazy remains opt-in and is not counted as a performance win.

  **Implementation audit:** the current probe still allocates a 19-field typed
  dynamic object, registers all field names, and routes first access through
  the universal getter and managed-value ownership path. It is therefore a
  lazy dynamic object, not a fixed native frame. More lazy flags or name caches
  do not satisfy R2.

  **Compiler-visible accessor checkpoint (2026-08-27):** the native transport
  now marks the 19-slot object as an HTTP Request frame, LLVM lowers field
  reads on the named `Request` type to
  `vj_rt_http_request_frame_get_field`, and non-frame objects fall back to the
  checked generic path. `zig build`, `zig build test-native-pipeline
  --summary line` (`273/273`), and `zig build test-cpp20-runtime`
  (`3205/3205`) pass. This closes the accessor-ABI wiring slice only. The
  storage is still backed by the dynamic-object arrays and managed ownership;
  R2 remains open until the handler receives a true fixed-slot frame and no
  public Request/Response aggregate is constructed on the hot route.

  **Fixed-slot storage checkpoint (2026-08-27):** the native HTTP frame now
  allocates fixed 19-slot arrays for field values, ownership, and lazy state;
  ordinary dynamic objects retain vector-backed storage. A matched real
  listener sample at 100 requests/concurrency 16 measured `957.1 req/s` with
  the fixed frame and `939.8 req/s` with the no-lazy path, with p95 latency
  `22.99 ms` and `22.80 ms` respectively. Both completed 100/100 requests,
  reused 85 keep-alive connections, and shut down gracefully. This is ABI and
  lifecycle evidence only; one round is insufficient for a performance claim.

  **Route-frame reuse checkpoint (2026-08-27):** the native typed path now
  reuses the ingress RequestFrame and already-bound Response for a direct,
  parameterless route without route middleware, writing route metadata into
  the fixed slots. VM, compatibility, parameterized, and middleware routes
  retain independent aggregate construction. Two-round listener samples were
  `991.98/895.01 req/s` for the reuse path and `953.21/895.68 req/s` for the
  no-lazy comparison. The variance is not stable enough for a performance
  claim; the result verifies the route reuse path under graceful real-listener
  execution only.
- [ ] Reduce native structured-event dispatch overhead at its owning runtime
  boundary. Direct JSON integer/boolean getters now avoid temporary VJ-value
  decoding, and nested static objects use a native JSON wrapper without
  recursive VJ decoding. The real c16 listener improved from `131.3 req/s` /
  `211.6 ms` p95 through `135.6 req/s` / `204.6 ms` p95 to `208.1 req/s` /
  `129.9 ms` p95. Native field storage now skips ownership graph walks for
  scalar values and boxed strings while retaining the full walk for
  aggregate-like values. Empty aggregate fields also skip the walk when they
  contain no nested ownership. The real c16 listener improved from `135.6
  req/s` / `204.6 ms` p95 through `208.1 req/s` / `129.9 ms` p95 to `250.9
  req/s` / `106.0 ms` p95 and then `282.3 req/s` / `92.4 ms` p95. The latest
  single-pass retain/root collection reached `287.4 req/s` / `92.1 ms` p95.
  Empty aggregate returned-value tracking now also skips root registration when
  no nested ownership exists. Express dispatch now uses an explicit type
  narrowing cast for structured poll events and no longer calls the general
  `_json_as_object` conversion at that boundary; two-round c16 measurements
  remained `282.9`/`284.1 req/s` with about `93.2 ms` p95, so no throughput gain
  is claimed. The dynamic ownership walker now classifies array/object handles
  under one registry lock; c1/c16 mixed body and keep-alive gates remained
  green, but the c16 native sample was `281.2 req/s` / `94.1 ms` p95, so this
  lock reduction is also not claimed as a throughput gain. `test-native-pipeline`
  and W15 remain green. The remaining work is to remove or specialize the
  generic aggregate/temporary-value path; do not claim scheduler completion
  from this optimization.
- The structured poll ownership boundary now transfers already-owned header
  strings from the backend queue into the versioned `VjPendingRequest` record,
  removing the second per-header string duplication during dequeue. The
  `PendingReq` destructor and ABI release path retain explicit cleanup for
  allocation failures and rejected records. Native pipeline stayed at
  `272/272`; the real c16 mixed listener stayed graceful with `120/120`
  responses and keep-alive reuse `105`, but the Debug native sample was
  `609.99 req/s` versus the prior `609.49 req/s`, so no throughput gain is
  claimed. This closes a redundant-copy ownership cost only; scheduler scaling
  remains open.
- The worker-ownership audit found process-global VM state in the VM dispatch
  and reflection bindings. `g_dispatch_vm`, its failure snapshot, and
  `g_reflect_vm` are now thread-local, so isolated worker VMs cannot overwrite
  each other's active VM or dispatch diagnostics. `zig build` passed after the
  change. This is a concurrency-safety prerequisite only: the Express `App`
  graph, closures, GC roots, and response writer completion path are still not
  transferable across workers, so libhv worker-thread parallelism remains
  intentionally unenabled.
- The router matching hot path now preserves the canonical uppercase method
  emitted by libhv without allocating through `string.toUpper` on every real
  request. Manual callers with non-canonical casing retain the previous
  case-insensitive normalization behavior. `zig build` and the W15 backend
  batch passed (`60 total, 61 passed, 0 failed`); no throughput gain is claimed
  until a repeated benchmark isolates this change.
- The same canonical-method fast path is now used by request dispatch,
  response HEAD detection, error responses, and CORS preflight checks. A real
  mixed HTTP smoke with `120` requests at concurrency `16` completed with
  `120/120` responses, keep-alive reuse `105`, and graceful shutdown; the
  one-round sample measured Node `8662.5 req/s`, VJ source `513.9 req/s`, and
  VJ native `599.9 req/s`. Because this sample also includes the existing
  scheduler and was not an isolated repeated experiment, it is regression
  evidence only, not a performance-win claim. Formatter was not run; it
  remains the explicit `test-vjfmt` lane.
- The libhv-to-VJ pending-request boundary now prefetches up to `16` HTTP
  requests per owner-thread queue lock into a thread-local per-server cache.
  VJ execution and `HttpResponseWriter::End()` remain on the original owner
  thread; stopping a server drains cached writers with `503` and releases
  their contexts. `zig build` and the W15 backend batch passed, and the real
  c16 smoke completed `120/120` with keep-alive reuse `105` and graceful
  shutdown. The one-round native sample was `606.4 req/s`, within the prior
  `~600-610 req/s` noise band, so this is recorded as a fixed-overhead
  optimization without a throughput-win claim. Multi-worker VM execution and
  response scheduling remain open.
- The request construction path now uses the transport's already-lowercase
  header names directly for cookie, host, proxy, and content-type extraction;
  the public case-insensitive header accessor remains unchanged. The follow-up
  real c16 smoke completed `120/120` with keep-alive reuse `105` and graceful
  shutdown; native measured `605.0 req/s`, still inside the established noise
  band. This is recorded as allocation reduction and compatibility regression
  evidence, not as a throughput win. Formatter was not run.
- Structured event construction now appends scalar fields and the nested
  `headers` object directly into the root yyjson mutable document. It no longer
  allocates temporary child documents or deep-copies each scalar/header into
  the event root; the borrowed nested wrapper keeps parent-owned lifetime
  explicit. `test-native-pipeline` passed `272/272`, W15 passed, and a real
  c16 smoke completed `120/120` with keep-alive reuse `105` and graceful
  shutdown. The one-round native sample was `615.7 req/s` (previous samples
  were about `600-610 req/s`), so this is recorded as a promising allocation
  reduction, not a stable throughput claim. Formatter was not run; it remains
  the independent `test-vjfmt` lane.
- Router matching now resolves the matched route's callable name and base URL
  only after the method and path checks succeed. This removes dynamic metadata
  work from every rejected candidate in the linear scan while preserving the
  existing route result contract. `zig build` and W15 passed (`60 total, 61
  passed, 0 failed`); a real c16 mixed listener completed `120/120` with
  keep-alive reuse `105` and graceful shutdown. The one-round native sample
  was `623.5 req/s`; this is regression evidence only, not a stable throughput
  claim. Formatter was not run.
- [x] Structured-path evidence: `zig build test-w15-backend --summary line`
  passed `60 total, 61 passed, 0 failed`; `zig build
  test-native-pipeline --summary line` passed `272/272`; a real listener smoke
  passed 30/30 for Node, VJ source, and VJ native with graceful shutdown.
  Native measured `548.6 req/s` and `2.42 ms` p95 in the small sample; this is
  not a stable competitiveness
  claim.

### VJ-ENG-B05-T02 — Specialize router and middleware dispatch

- Profile route lookup and `dispatch` calls on realistic route trees.
- Replace avoidable dynamic name lookup/allocation on hot paths with owned,
  typed route/middleware records where the language contract permits.
- Replace per-middleware `Request` reconstruction and closure-based shared
  continuation state with one owner-local request context and an explicit
  middleware decision ABI: `continue`, `responded`, `error`, or `pending`.
- Keep route, global middleware, route middleware, parameter handlers, and
  error middleware on the same request context. Materialize public aggregate
  views lazily only on a checked escape to unsupported or polymorphic code.
- Gate the general execution model with allocation/profile limits as well as
  throughput: ordinary synchronous middleware must not allocate a replacement
  19-field request aggregate or a continuation closure per layer.
- Verify conditional continuation, response short-circuit, synchronous error,
  Promise rejection, mounted routers, parameters, streaming, abort, and slow
  readers before treating the frame-native middleware machine as complete.
- Do not add compatibility aliases or workaround paths.

#### B05-T02 root-cause checkpoint — 2026-08-28

- A paired ReleaseFast c16/600 diagnostic measured the compiler-owned shape
  plan at `40,427.6 req/s` and the same executable with route planning disabled
  at `9,264.3 req/s`; Node Express measured `19,158.5` and `17,928.9 req/s` in
  those rounds. This isolates the remaining gap to general framework dispatch,
  not libhv transport.
- General dispatch averaged `0.064 ms` versus `0.001 ms` on the planned lane.
  Across 600 requests it destroyed 25,797 boxed values, 2,200 arrays, and
  5,000 objects. The next task is therefore the shared frame-native middleware
  machine, not another benchmark-route response recognizer.
- A ten-process isolated readiness probe measured the already-built native
  fixture at a 7.05 ms mean and Node at 51.51 ms. Fixed-order combined-harness
  startup values are not accepted as closure evidence until rounds are
  isolated and randomized.
- The first shared-context middleware slice is implemented with a typed
  `continue` / `responded` / `error` / `pending` ABI. Exact synchronous
  `next()`, `sendText(...)`, and `next(createHttpError(...))` handlers execute
  in registration order on one native request frame; unsupported shapes enter
  the canonical aggregate dispatcher. A duplicate planned-handler/full-app
  dispatch defect discovered during this work is fixed at its runtime owner.
- `check-native-http-middleware-plan` now proves real-listener continuation,
  response short-circuit, synchronous error status/body, route middleware
  order, and negative fallback. `test-native-pipeline` passes `273/273` in
  ReleaseFast.
- A one-round c16/600 implementation diagnostic measured VJ native middleware
  at `27,132.2 req/s`, Node Express middleware at `17,480.7 req/s`, native
  dispatch at `0.002 ms` average, and zero request-scope destruction for boxed
  values, arrays, and objects. This is not closure evidence for the full task.
- The same artifact separated listener startup from source startup: the native
  listener trace reached readiness in `3.244 ms`, while the source-development
  lane required `2,778.6 ms` to become HTTP-ready and measured `3,715.0 req/s`.
  The next startup work belongs to persistent compiled artifacts and dependency
  caches, not to another listener fast path.
- Keep B05-T02 open for conditional continuation, Promise rejection and
  `pending` resume, mounted routers, parameters, streaming, abort, slow readers,
  repeated c1/c16/c64 stability, and security evidence.
- A follow-up source-startup audit proved that the earlier multi-second source
  result was a cold full-graph build, not a warm-cache result. With one isolated
  cache the old path reached readiness in `2,442.3 ms`; the next process hit the
  linked bytecode in `5.80 ms` and reached readiness in `55.2 ms`.
- Ordinary non-watch `run` now compiles and persists the self-contained entry
  first instead of synchronously materializing all 28 future incremental
  artifacts. The same workload measured `1,073.6 ms` cold and `53.6 ms` warm.
  This is a local implementation diagnostic; semantic/IR/bytecode cold cost and
  repeated randomized startup remain open.
- Run-cache ABI 18 validates logical module identity plus source, compiler,
  exported-API, dependency-API, and bytecode-content fingerprints. The startup gate proves that
  a same-size, same-mtime source mutation invalidates stale bytecode.
- Startup tracing no longer has duplicate process-global owners in
  `vj_native_link` and `libvj_core`. Native artifacts use a private native trace
  implementation; CLI/VM listener events use the dynamic-core owner. The VM
  and native JSONL trace gate, W15 backend batch (`0 failed`), and native
  pipeline (`273/273`) pass. Formatter remains outside this lane.
- The first versioned installed bytecode-pack slice is complete and degrades to
  normal compilation when unavailable. The next cold-start unit is the
  relocatable semantic-interface image plus aggregate archive/link input, not
  another warm-entry cache or listener optimization.
- A same-host replay of the 29-module Express fixture measured `1,040.3 ms` for
  source execution versus `32.8 ms` to listener readiness for its linked
  `.vjbc`. The source lane spent `207.5 ms` in semantics, `576.1 ms` in IR, and
  `235.3 ms` in bytecode generation, so about 97% of the remaining elapsed time
  is compiler work rather than VM/listener initialization.
- Do not close this item with the existing native object or a bytecode-only
  bundle. Source imports require a relocatable serialized semantic interface
  for exported values/types/generics, executable module bytecode, and an
  ordered dependency/initializer graph. Pack identity must be logical-module
  and content/toolchain based; absolute installation paths are validation
  inputs only, never the persistent identity.
- Add relocation, incompatible-ABI, changed-source, corrupted-interface, and
  missing-pack gates. Every rejected pack must fail closed to normal source
  compilation; a valid installed pack must prove that stdlib modules do not
  enter parse, semantic, IR, or bytecode compiler phases.

### VJ-ENG-B05-T03 — Optimize JSON and body handling safely

- Benchmark JSON encode/decode, multipart upload, headers, and response paths.
- Add native fast paths only with equivalent validation, redaction, CORS, and
  upload-security tests.

### VJ-ENG-B05-T04 — Complete Express product conformance

- Define the maintained VJ Express contract: app lifecycle, routing,
  middleware order, params, errors, body parsing, response semantics,
  streaming/keep-alive, and testing utilities.
- Compare behavior and cost against the corresponding Node/Express workloads.
- Verify middleware order, `next` behavior, error middleware, mounted routers,
  async/Promise rejection, and request/response streaming. Publish the
  supported middleware ecosystem boundary and negative tests for unsupported
  behavior.

### VJ-ENG-B05-T05 — Prove multi-core scaling

- Define the supported process/worker model for using multiple cores.
- Measure readiness, load distribution, graceful restart/shutdown, worker
  failure, and state-sharing boundaries under a fixed concurrent workload.

### VJ-ENG-B05-T06 — Add performance diagnostics

- Provide repeatable CPU, allocation/GC, event-loop lag, startup-phase, and
  request-tail-latency artifacts.
- Measure diagnostic overhead and keep it below an agreed budget in normal
  production mode.

## VJ-ENG-B06 — Competitive closure and release

### VJ-ENG-B06-T01 — Run the full comparison matrix

- Run cold, warm, packaged, development-edit, HTTP, JSON, middleware, router,
  upload, streaming, CPU-bound, multi-core, overload, and realistic VJBlog
  workloads on both runtimes.
- Publish raw data, harness version, environment, and statistical summary.

### VJ-ENG-B06-T02 — Integrate the fast path into npm/release

- Ship the supported prebuilt/build-once API path for supported platforms.
- Keep Linux container substitution and macOS host evidence explicit; do not
  claim unbuilt platforms as verified.

### VJ-ENG-B06-T03 — Add regression gates and close the Matrix

- Add startup, throughput, tail-latency, memory, correctness, and security
  thresholds to CI/release checks.
- Mark Matrix cells complete only after current raw evidence exists.

## Definition of done

- VJ applications have a first-class precompiled runtime artifact.
- Ordinary production startup performs no full source-graph compilation.
- Development startup reuses a persistent compiler/module service and dirty
  closure.
- VJ Express HTTP and dispatch performance are measured independently and are
  at least Node-comparable on all declared workloads.
- Event-loop, worker isolation, streaming/backpressure, multi-core scaling,
  and Express semantic boundaries have direct evidence.
- VJ exceeds Node on at least one declared workload by the published target,
  while preserving correctness, security, and memory budgets.

## Root-cause checkpoint — 2026-08-27

### Optimization propagation correction — 2026-08-27

The benchmark audit found that the Zig optimization mode was not propagated to
the generated native stdlib object. `build/runtime.zig` launched the VJ native
compiler without `--opt`, which forced the default VJ `O0` path even when the
outer artifact was ReleaseFast. The build graph now maps the four Zig modes to
VJ optimization levels and the ReleaseFast build log reports `Opt: O3` for
`libvj_stdlib_native.o`.

Verification used the existing real listener harness with 400 requests,
concurrency 16, keep-alive, strict response bodies, and two rounds. Node
measured `14,638.6/14,880.4 req/s`; VJ source measured `3,810.9/4,896.6
req/s`; VJ native measured `3,648.7/3,296.5 req/s`. Native p95 was
`6.76/7.30 ms`; Node p95 was `1.83/1.87 ms`. Every request passed, socket reuse
was `385`, and all processes shut down gracefully. This is a root-cause
baseline correction and not a Node-parity claim. The remaining primary tasks
are the fixed parameterized handler ABI, request-region allocation, direct
response commit, and multi-owner scheduling.

A ReleaseFast profile of the same listener workload measured
`ingress_avg_ms=0.070`, `dispatch_avg_ms=0.262`, and `reply_avg_ms=0.010` over
401 requests. The profiled native round reached `3,111.4 req/s`, versus Node
at `15,768.4 req/s`. This confirms that the remaining concurrency gap is not
primarily response writing: the VJ application still serializes all handler
execution through one owner loop. Per-worker RequestFrame ownership, bounded
MPSC transfer, response-writer affinity, cancellation, and graceful shutdown
must be implemented and tested before changing the transport thread count.

- Release native code previously emitted `vj_native_introspection_frame_enter`,
  `vj_native_introspection_frame_leave`, and per-local
  `vj_native_introspection_local_store` calls unconditionally. These are now
  emitted only for `--debug` native builds; the debug reflection boundary is
  retained.
- Verification: `zig build` passed; `zig build test-native-pipeline
  --summary line` passed `272/272`; formatter was not run.
- Repeated real c16 HTTP evidence after this change: Node `8,149.1 req/s`, VJ
  source `553.5 req/s`, VJ native `879.5 req/s`; all requests succeeded,
  keep-alive reuse was `105`, and shutdown was graceful. The native result is
  approximately 41% above the previous `623.5 req/s` sample, but remains about
  9.3x below Node. This isolates introspection as a real but partial cost.
- The remaining primary root-cause work is not another router micro-change:
  eliminate per-request VJ dynamic-value/aggregate ownership and generic-call
  boundaries from the hot handler path, then provide a parameterized-handler
  native tier and a multi-owner scheduler. The current VM promotion rule only
  promotes zero-argument, capture-free functions, so it cannot optimize the
  `Request`/`Response` handlers used by this benchmark.
- A first V8-style monomorphic cache slice now caches the validated dynamic
  object/array handle on each worker thread, avoiding repeated global handle-set
  mutex checks for the same live receiver while retaining the checked miss path
  and cleanup invalidation. The fixed-arity callable path also has a
  thread-local hot target/signature entry. A fresh c16 run measured native
  `864.1 req/s`, within noise of the prior `868.6-879.5 req/s`; this slice is
  correctness/architecture groundwork, not a throughput claim.
- The next call-site slice adds `tryCall2Direct` for statically known VJ
  function values at the common Express route boundary. It preserves the
  checked dispatcher for closures, native callables, and malformed values, and
  VM execution keeps the existing checked semantics. A fresh real c16 run
  completed with Node `8,827.9 req/s`, VJ source `553.1 req/s`, and VJ native
  `877.0 req/s`; all requests succeeded, keep-alive reuse was `105`, and
  shutdown was graceful. This remains within the existing native range, so it
  is not a throughput-win claim. Native pipeline passed `272/272` and the W15
  backend batch reported `0 failed` (`60 total, 61 passed`, including one
  historical stress-runner skip). Formatter was not run.
- The real native dynamic-object field path now carries a shape version plus
  cached field-name hash/length metadata and a four-entry monomorphic lookup
  cache. Renaming a field advances the shape version, so stale entries are
  rejected before the checked lookup continues. A fresh c16 run measured Node
  `8,959.4 req/s`, VJ source `575.3 req/s`, and VJ native `887.9 req/s`; all
  requests succeeded, keep-alive reuse was `105`, and shutdown was graceful.
  This is still within the previous native range and is not a throughput-win
  claim. The result confirms that name lookup is not the dominant remaining
  cost; request aggregate lifetime/ownership, parameterized handlers, and
  multi-owner scheduling remain the primary architectural work.
- The first request-scope ownership boundary is now wired into
  `dispatchRequestCore`. Native scope tracking records request-created dynamic
  arrays/objects and boxed JSON/arrays; scope end reclaims only values absent
  from returned, stored, argument, and async root sets. VM scope calls are
  no-ops. A real c16 listener run completed 120/120 requests with keep-alive
  reuse `105` and graceful shutdown; native measured `817.9 req/s` versus Node
  `9,627.6 req/s`. The lower native sample includes explicit scope cleanup and
  is not a throughput claim. W15 reported `0 failed` (`60 total, 61 passed`);
  formatter was not run. Multi-request escape stress and a true arena
  allocator remain open.
- The derived architecture and execution batches are consolidated in
  `docs/plan/vj-node-derived-runtime-architecture-2026-08-27.md`, covering
  libuv ownership, worker-pool completion, V8 shapes/ICs, tiered compilation,
  request arenas, and multi-owner event loops.
- A native `serverPollRequest` typed-Request probe was implemented as an
  opt-in experiment and then kept disabled by default after a controlled
  100-request/concurrency-8 run measured `1,044.9 req/s` enabled versus
  `1,034.4 req/s` disabled, with higher RSS when enabled. The probe is not
  counted as a completed performance task. The next owning task remains a
  genuine borrowed/lazy request frame coupled to the parameterized handler
  ABI and direct response commit; `zig build` and native pipeline `272/272`
  passed, and formatter was not run.

- The parameterized native-tier foundation is now implemented. LLVM dispatch
  metadata is returned with each promoted JIT address, and the VM selects a
  fixed-arity call shape for zero-to-six non-variadic arguments, including
  typed integer, floating-point, string, and aggregate return categories. The
  focused parameterized promotion regression and the full native pipeline pass
  (`273/273`); the C++20 runtime wrapper suite passes (`3472/3472`). This does
  not yet close Express promotion: the HTTP path still materializes owned
  Request/Response aggregates. The JIT now uses a minimal, contract-derived
  runtime ABI and maps referenced declarations to the loaded runtime; the
  runtime-backed promotion fixture promoted `hotJson` successfully. Cached
  dependencies can now be rebuilt with retained IR, but `std/json::nodeType`
  still fails promotion because the JIT execution engine is per-module and its
  cross-module VJ call graph is not linked into the promoted unit. This is a
  newly isolated blocker, not a completed dependency-tier task. Formatter
remains independent and was not run.

- The native owned-closure lowering defect found during the current Node
  architecture audit is fixed. The lambda optimizer now emits `IR_LOAD_FUNC`
  for the raw entry point before `vj_closure_pack_owned`; it no longer creates
  an environment and passes that environment as executable code. The focused
  native pipeline remains green at `273/273`, including struct function-field
  transport. This is a correctness closure, not evidence of Express promotion
  or Node-level throughput.

- The HTTP owner now drains up to 16 ready requests per framework turn while
  preserving an independent request scope and response completion for each
  request. A controlled 100-request/concurrency-16 run measured `976.3 req/s`
  before the change and `993.5 req/s` after it; this is variance-level and is
  retained as scheduling groundwork, not a throughput win. The runtime still
  exposes an indexed typed field-read primitive, but compiler emission was
  withdrawn from the general `IR_STRUCT_GET` path after it rejected valid
  generic/interface values recovered through `any`. Generated exact-shape
  guards, managed Request/Response ABI, and real Express promotion remain
  open.

- The Request materialization audit found that the opt-in typed-request probe
  still eagerly allocates the complete 19-field aggregate plus query, cookie,
  header, route, and body values. The framework-side duplicate `createRequest`
  pass was removed, but the typed probe remains representation-only rather than
  a borrowed/lazy frame. A controlled 100-request/concurrency-16 run measured
  `983.8 req/s` with the probe enabled and `950.7 req/s` in the adjacent
  disabled run; this is variance-level and is not counted as a throughput win.
  The managed Request/Response ABI and lazy field access remain open.

- A borrowed/lazy RequestFrame injection was withdrawn after the full native
  pipeline exposed an unsafe nominal-type assumption in generic/interface
  aggregate traversal. `test-native-pipeline` is restored to `273/273`; the
  RequestFrame remains an open design task requiring separate frame storage,
  explicit shape identity, and a managed ownership contract. No lazy-frame
  throughput claim is made.

- The native JIT ABI now includes a host-owned `NativeJITSymbolResolver`.
  Lookup consults the embedder before platform dynamic symbols, preserving
  `vj_core`/backend layering for static and hidden-linkage executables. The CLI
  now links `vj_native_link` and injects its resolver into the VM; the real
  JSON promotion workload progressed past runtime-symbol resolution. It now
  fails on cross-module VJ calls such as `std/array.vj::len`, so the resolver
  boundary is closed while JSON/Express promotion remains blocked by retained
  module graph linking. This is not a throughput claim.

- The initial native worker benchmark was invalid because it used a stale
  ReleaseFast artifact. After rebuilding, `VJ_NATIVE_WORKERS=4` entered the
  shared-runtime loop and produced `socket hang up` under real concurrency-16
  load; a single-worker run completed successfully. The shared-runtime worker
  path is safety-gated and falls back to the owner loop for more than one
  worker. Multi-core execution remains open until isolated per-worker
  runtime/process ownership, cancellation, overload, failure handling, and
  repeated stress evidence are implemented.

- Request-created native dynamic handles now use a thread-local registry and
  are promoted to the process-global root index only when they escape into a
  persistent/runtime root. The native pipeline remained green at `273/273`.
  A two-round real ReleaseFast listener run measured VJ native
  `3,650.5/3,772.5 req/s` against Node `14,891.2/16,572.9 req/s`; this is an
  ownership/lock-path correction, not a throughput win. Boxed-object lifetime,
  allocator traffic, isolated worker runtime ownership, and the complete
  Request/Response execution graph remain open.

- A fresh ReleaseFast concurrency sweep established the scaling ceiling:
  VJ native measured `3,563-4,433 req/s` at c1, `5,301-5,411 req/s` at c16,
  and `5,224-5,408 req/s` at c64, while Node measured `6,092-6,500`,
  `14,678-16,441`, and `15,259-16,194 req/s`. The VJ owner loop stops scaling
  after c16. This is the evidence gate for the next batch: implement isolated
  per-worker runtime contexts and explicit distribution before claiming any
  further Node competitiveness.

- Native `ProcessChannel` groundwork now exists on POSIX: child stdin/stdout
  are connected through `socketpair`, the parent endpoint is non-blocking,
  partial writes are handled, receive has a bounded read/timeout, and close
  reclaims the descriptor. `zig build` passed. This remains an infrastructure
  slice only; VJ contract registration, framed messages, VM parity, listener
  transfer, supervisor lifecycle, and worker-runtime isolation are still open.

- Process-boundary audit found that `std.process` currently exposes only
  argv-only spawn/wait/terminate/kill/close. It has no IPC channel, transferred
  listener handle, worker lifecycle events, or supervisor contract. A group of
  independently spawned processes therefore cannot be counted as a Node
  cluster implementation. Add the owned IPC/transfer record and lifecycle
  contract before implementing isolated runtime workers; do not use process
  count alone as scaling evidence.

- Boxed-object request ownership was moved local-first. Request-created arrays
  and JSON wrappers no longer enter the process-global registry on allocation;
  lookup checks worker-local ownership first, and persistent/returned roots
  promote the object explicitly. C++20 runtime tests passed `3295/3295` and
  native pipeline tests passed `273/273`. A fresh ReleaseFast 400-request,
  concurrency-16 listener benchmark measured Node `14,678.0-16,441.1 req/s`
  and VJ native `5,301.5-5,410.8 req/s`, improving over the prior
  `3,650.5-3,772.5 req/s` sample but remaining about 3x behind Node. This
  closes one ownership bottleneck only; the full Request/Response graph,
  fixed handler ABI, allocator path, and isolated worker runtime remain open.

- The framed `ProcessChannel` substrate is now shared by VM and native process
  owners and exposed through `std.process.spawnChannel`, `sendFrame`,
  `receiveFrame`, and `hasChannel`. A real `/bin/cat` child-process round-trip,
  descriptor reclamation, and the 1 MiB rejection case pass through
  `zig build test-native-process-channel`; the VM fixture and ReleaseFast
  native fixture also pass. Listener transfer, supervisor lifecycle, and
  worker-runtime isolation remain open, so this is not yet a cluster claim.

- An opt-in integrated native owner loop now transfers a callback-owned
  `VjPendingRequest` directly from libhv to the native VJ owner, avoiding the
  mutex/CV queue. The real mixed c16 gate completed `120/120` responses,
  keep-alive reuse `105/120`, and clean shutdown. It remains experimental until
  fixed RequestFrame/ResponseSink ownership, repeated performance evidence,
  and isolated worker-runtime supervision are complete.

- The owner-local `VjHttpRequestFrame` now includes a fixed borrowed header
  view. Native frame loading reads headers and cookies through that view after
  transport ownership transfer, and frame move tests verify that the view is
  preserved and cleared exactly at the move boundary. Verification passed
  `3531/3531` C++20 runtime tests and `273/273` native pipeline tests. This is
  ABI groundwork only; the response sink, fixed handler entry, and full
  Request/Response graph elimination remain open.

- The transport audit confirmed a structural double-loop boundary: libhv uses
  one server thread, copies request data into a mutex/CV `PendingReq` queue,
  and the VJ owner later polls and dispatches it. This is now the next hard
  architecture gate. Implement integrated isolated-owner readiness and direct
  response commit before attempting more thread-count or field-cache tuning;
  retain the queued path for VM/compatibility execution.

- Fixed RequestFrame callback delivery now passes a real native listener smoke:
  public type authorization, fixed-slot lazy materialization, and native
  dynamic-object participation in `json.nodeType`/`objectHas` were corrected at
  their owning runtime layers. `GET /health`, `GET /api/items/42`, and `POST
  /api/echo` returned the expected bodies. The first ReleaseFast c16 run
  completed `120/120` requests at `1,078.5 req/s`, but forced shutdown and is
  not a throughput credit. The frame remains opt-in until generic dispatch is
  replaced by a specialized handler ABI and graceful terminal response
ownership is proven under repeated load.

- Exact static routes now take a direct comparison path in `matchRouteInfo`;
  parameter, wildcard, regex, and mounted routes retain the canonical matcher.
  A real ReleaseFast c16 mixed run completed `120/120` requests at `3,145.5
  req/s` with graceful shutdown. This is not a throughput credit because it is
  one variance-prone sample. The remaining route-plan task is a compiled route
index plus fixed handler entry, not further linear-scan micro-optimization.

- Route-index audit corrected the status of `stdlib/express/radixRouter.vj`:
  it is an experimental JSON-array scan and is not wired into the maintained
  `matchRouteInfo` path. It cannot close the Node-style route-plan requirement.
  The remaining implementation must provide an immutable method/path index
  with route precedence, middleware metadata, parameter extraction, and direct
handler identity; the exact-route comparison is only groundwork.

- The maintained `Router` now owns an immutable exact-route index plus a
  first-pattern boundary, rebuilt on registration and mount. The matcher uses
  it only when Express precedence remains provably unchanged. A real c16 run
  completed `120/120` requests at `2,989.0 req/s` with graceful shutdown, so
  this is correctness/precedence evidence only, not a performance credit. A
  full method/path trie or hash index and fixed handler entry remain required.

- The integrated native HTTP callback now carries and explicitly enters the
  originating `VjVM*` on the libhv callback thread; the native-link archive
  owns the small VM-context TLS bridge required by native artifacts. ReleaseFast
  build and native pipeline verification passed `273/273`. This removes an
  implicit thread-to-VM association but does not yet isolate native roots,
  promise/task state, response maps, or handler values per worker. It is an
  ownership-contract checkpoint, not a throughput claim; the next task is a
  real per-worker runtime context with explicit lifetime and transport ownership.

- Native executables do not own a `VjVM`; the integrated listener previously
  rejected that valid deployment mode and silently fell back to the legacy
  poll loop. The owning callback now treats VM entry as optional for native
  artifacts, and an experimental immutable static-route plan is built from
  the application graph for exact routes without middleware. A real
  ReleaseFast c16 run observed `route_plan_hits=81/121` after the fix and
  completed all `120/120` assertions with graceful shutdown. The mixed
  workload measured `1,415.9 req/s` in that round, so no performance credit is
  claimed; parameterized/body/middleware routes still use the canonical path.
  The plan is therefore an integration checkpoint, not completion of R2.

- The post-change real HTTP check completed `120/120` body assertions and
  keep-alive reuse `105/120`: Node `8,817.1 req/s`, VJ source `2,410.8 req/s`
  with a cold module graph and forced shutdown, and VJ native `3,363.5 req/s`
  with graceful shutdown. This confirms no semantic regression from explicit
  VM entry, but is not a performance credit or a warm-start comparison.

- Integrated native execution now uses an explicit `NativeHttpWorkerState` for
  response-sent and middleware-error records. The compatibility path retains a
  separate default state, and rate-limit state remains process-wide by contract.
  ReleaseFast build and the native pipeline passed `273/273`. This is the first
  lifecycle-state ownership migration toward Node-style worker isolation; native
roots, promises, tasks, and handler values remain open.

- Native task admission now routes VM-owned tasks into per-VM ready queues;
  host-only tasks retain the compatibility queue, and each pump consumes only
  its current VM queue. The global handle registry/mutex remains for completion,
  cancellation, and legacy lookup. ReleaseFast build and native pipeline
  verification passed `273/273`; this is queue ownership groundwork, not final
  lock-free or multi-worker scheduling.

- Native task admission now maintains a VM-keyed owner registry and resolves
  active-VM lookups through it first; close and runtime cleanup remove records
  from both the owner and legacy global indices. The global index remains for
  cross-thread completion and legacy handle APIs. ReleaseFast build and native
  pipeline verification passed `273/273`; full registry isolation and lock-free
  completion remain open.

- Native task records now retain their admitting `VjVM*`, and the task pump
  selects only tasks owned by the current VM while preserving other owners'
  queue entries. Host-only calls retain the legacy owner-thread fallback.
  ReleaseFast build and native pipeline verification passed `273/273`. The
  task map/queue mutex, Promise storage, and native roots remain shared, so
  this is ownership correctness groundwork rather than multi-worker execution.

- Active-VM task lookup now refuses to fall back to the global registry when an
  owner-local lookup misses. Completion/close is therefore owner-aware, and
  cancellation retains the future before releasing the task lock so cancel and
  release cannot race record lifetime. ReleaseFast build and native pipeline
  verification passed `273/273`; global completion indexes, Promise storage,
  native roots, and handler values still require worker isolation.

- Language Promise records now capture their creating `VjVM*` and host-call
  context; derived Promises inherit that realm, reaction jobs restore the owner
  VM before handler invocation, and VM GC asks for roots from that owner only.
  Unhandled-rejection handlers are VM-keyed for VM-owned Promises. ReleaseFast,
  C++20 runtime (`3459/3459`), and native pipeline (`273/273`) verification
  passed. The handle table and mutex remain process-shared, so full per-realm
  storage and lock reduction are still open.

- Thread-local event-loop jobs now carry an owner `VjVM*`; nextTick and
  microtask drains consume only the active VM's jobs, and Promise reactions use
  an explicit parent-owner enqueue path for external settlement. This prevents
  same-thread cross-VM callback execution. ReleaseFast, C++20 runtime
  (`3466/3466`), and native pipeline (`273/273`) verification passed. Queue
  storage and libuv host-pump lifecycle isolation remain open.

- Owner-tagged event-loop jobs now use mutex-protected queues keyed by `VjVM*`
  for cross-thread delivery. An external Promise settlement can therefore
  reach the owning VM drain rather than remaining in the settling thread's TLS
  queue; VM destruction removes its queue entry. ReleaseFast, C++20 runtime
  (`3464/3464`), and native pipeline (`273/273`) verification passed. Explicit
  wakeup signaling and in-flight queue reclamation remain open.

- Cross-thread owner-queue delivery now signals a libuv `uv_async_t`; the
  callback does not execute VJ code, and the owner VM drains its queue after
  `UV_RUN_ONCE` returns. This removes poll-only discovery for blocked owner
  loops while preserving VM affinity. ReleaseFast, C++20 runtime
  (`3463/3463`), and native pipeline (`273/273`) verification passed. Wakeup
  coalescing, per-worker libuv loops, and in-flight job reclamation remain open.

- VM owner queues now use an explicit liveness registration gate: creation
  registers after initialization, enqueue rejects post-teardown owners, and
  destruction removes the queue before VM memory is freed. `uv_async_send`
  wakeups are coalesced with an atomic pending bit and reset/retried correctly
  on callback or send failure. ReleaseFast, C++20 runtime (`3459/3459`), and
  native pipeline (`273/273`) verification passed. In-flight payload
  reclamation and per-worker libuv loop ownership remain open.

- Owner-loop jobs now support an optional discard callback. VM release and test
  reset detach queued jobs under lock and reclaim Promise reaction retains,
  VM callback roots, and native closure retains after unlocking; ordinary
  borrowed callbacks remain unaffected. ReleaseFast, C++20 runtime
  (`3453/3453`), native pipeline (`273/273`), and `git diff --check` passed.
  Dedicated teardown stress coverage and per-worker libuv loop ownership
  remain open.
- Borrowed direct-request ABI is now used by the synchronous native callback:
   the integrated libhv path avoids constructing the compatibility `PendingReq`
   and copies only the header lookup state needed by the existing reply API.
   The owned poll ABI remains unchanged. A two-round ReleaseFast c16 run
   completed all assertions, measuring native `4195.4` and `3903.0 req/s` vs
   Node `9261.1` and `11047.5 req/s`; no stable performance credit is assigned.
   Dynamic Request/Response materialization and generic handler execution remain
   the dominant open boundary.

- The native route-plan slice now has a real exact-route frame/sink handler ABI.
  `VjHttpRequestFrame` is prepared from the callback-owned transport record and
  `VjHttpResponseSink` commits directly to libhv, bypassing dynamic
  `Request`/`Response` construction for this route class. A real native
  listener fixture initially returned 500 because raw native aggregate integer
  fields were decoded as boxed VJ values; the `-2` native handler marker became
  zero and selected the legacy path. The owning runtime decoder now preserves
  raw machine integers while decoding boxed primitives. The repaired fixture
  returns `200 OK` and `GET /native`; C++20 runtime `3203/3203` and native
  pipeline `273/273` pass. No throughput credit is assigned; parameterized,
  middleware, worker-isolation, and multi-round performance work remain open.

- The native exact-route plan now builds a method/path hash index in addition
  to its registration-ordered vector. The first matching route remains the
  winner for duplicate registrations, while wildcard and HEAD-to-GET fallback
  retain explicit semantics. Real native listener verification passed GET,
  POST, and HEAD requests after the change. This is a router correctness and
  lookup-shape checkpoint, not a throughput credit; parameter routes,
  middleware specialization, and multi-worker execution remain open.

- The frame/sink ABI now includes `httpFrameHeader(frame, name)` and
  `httpFrameBody(frame)`. Header matching is case-insensitive and body data is
  copied at the language boundary while the transport frame remains borrowed.
  The real listener fixture verifies GET header/empty-body behavior and POST
  header/body behavior with `200 OK`. C++20 runtime `3210/3210` and native
  pipeline `273/273` pass; formatter is intentionally outside this lane. JSON
  fast serialization, middleware/parameter route specialization, and worker
  isolation remain open.

- The immutable route plan now validates the v2 frame/sink ABI at plan-build
  time and uses a direct frame-handler entry on the request path. Checked
  signature resolution remains the fallback for non-plan callers and invalid
  targets. Real GET/POST listener verification remains green and native
  pipeline verification passed `273/273`; this is a dispatch-overhead
  reduction checkpoint, not a throughput credit.

- The native exact-route fast plan now enforces the router's first-pattern
  boundary. An exact hash hit registered after an earlier parameter, wildcard,
  or regex route is excluded from the fast plan, leaving the canonical matcher
  to preserve Express registration precedence. Existing real native GET/POST
  listener verification remains green; no throughput credit is assigned.

- The integrated native response path now transfers the borrowed libhv writer
  and context through the pending request and commits through the response
  sink directly. A macOS arm64 c16/200 raw comparison measured VJ native
  `33,400.1 req/s` versus Node `25,536.8 req/s`, with strict bodies,
  keep-alive reuse `185/185`, and graceful shutdown. The legacy Express-shaped
  lane remained `465.3 req/s` for VJ native versus Node `12,569.3 req/s`.
  This closes the raw transport experiment, not Express compatibility
  performance; dynamic Request/Response materialization and serialization
  remain the next root-cause work.

- `test-native-pipeline` now explicitly depends on installation and platform
  normalization of `libnet_backend.a`, preventing stale ABI archives.
  Verification: native pipeline `273/273`, C++20 runtime `3460/3460`, and
  `git diff --check` pass; formatter remains outside the main test line.

- Static shape metadata is now shared for native hot-path `Request`, `Response`,
  and route field names; dynamic renaming remains exclusive. A fresh macOS
  arm64 ReleaseFast c16/200 run measured VJ native compatibility at `4,092.7
  req/s` versus Node Express `10,360.6 req/s`, about 20.6% better than the
  previous VJ `3,393.6 req/s` sample. This confirms shape setup was a real
  contributor but does not close M12. Formatter was not run.

- Benchmark-correctness audit: the ordinary native executable was previously
  measured without explicitly enabling the integrated owner callback and
  route plan. The benchmark now sets `VJ_NATIVE_INTEGRATED=1`,
  `VJ_NATIVE_ROUTE_PLAN=1`, and `VJ_NATIVE_WORKERS=1` for that lane. This
  exposed an ownership defect: lazy request conversion moved the transport
  request into the frame context but left the response sink pointed at the
  cleared source record. The owner is now rebound to the moved request before
  an ordinary direct handler runs. A real listener returned the expected
  `200` bodies for `/health`, `/api/items/42`, and `POST /api/echo`.

- Route-plan correctness now considers method overlap. The former global
  first-pattern guard incorrectly excluded `POST /api/echo` after an earlier
  `GET /api/items/:id`; only a prior pattern that can claim the candidate
  method now blocks the exact route. The c16/200 profile records 134 plan hits
  of 201 requests (the two exact routes), while the parameter route preserves
  the canonical path.

- The corrected c16/800 three-round result is a root-cause measurement, not a
  throughput win: Node Express averaged `22,140.0 req/s`, cached VJ source
  Express `4,397.7 req/s`, and VJ native public-aggregate Express `1,204.7
  req/s`. The same harness's raw frame/sink lane averaged VJ `44,866.2 req/s`
  against Node `34,698.1 req/s`. A c16/200 profile attributes the difference
  to the managed framework path: the public lane averaged `0.512 ms` dispatch
  and 8,328 boxed values over 201 requests; the frame/sink lane averaged
  `0.002 ms` dispatch and 22 boxed values. Transport/reply time was about
  `0.007-0.009 ms` in both lanes. This invalidates further transport-only or
  field-cache-only work as the main path to Node competitiveness.

- **Next critical task — B05-T01A-R2A: source-compatible ordinary-handler
  frame lowering.** For an eligible no-middleware route, compile the existing
  `func(Request, Response) -> void` handler into a frame/sink entry that uses
  typed request slots and direct JSON response construction without creating
  a public dynamic aggregate. Guard eligibility with the existing route plan;
  preserve the full public aggregate fallback for middleware, parameter,
  reflection, escaping, async, and unsupported JSON patterns. Required gate:
  real listener GET/POST/parameter parity; c1/c16/c64 repeated comparison;
  boxed values and dispatch time must decline in the ordinary public-source
  fixture; VM/native and deoptimization/fallback correctness must remain green.
  This is the VJ equivalent of V8 specializing stable shapes and call targets,
  not a separate user-visible raw-handler API.

  **Initial ordinary-handler specialization proof (2026-08-27):** the native
  backend now detects two strict, source-compatible `RouteHandler` shapes and
  registers compiler-owned frame/sink sidecars before `main`: a single
  `sendText(res, "literal")` statement, and a literal-only
  `json.object()` / `json.objectSet(...)` / `sendJson(res, payload)` sequence.
  The route plan replaces only a normal direct handler whose function pointer
  has a registered sidecar; every other handler retains the aggregate ABI.
  `tests/express/autoNativeRouteServer.vj` proved with a real
  native listener that `POST /automatic` and `POST /automatic-json` enter
  `frame=1` and return their expected text/JSON bodies, while the same regular
  handler mounted as `GET /fallback` remains `frame=0` and uses the checked
  aggregate path. This establishes equivalence and fallback, not a throughput
  claim; profiling and c1/c16/c64 comparison remain required before closing
  B05-T01A-R2A.

  **Isolated same-process cost proof (2026-08-27):** using one release-native
  listener, 16 keep-alive connections, and 1,600 successful requests per lane,
  the ordinary `staticText` handler reached `39,727.5 req/s` through the
  automatic POST sidecar, versus `939.8 req/s` through its GET aggregate
  fallback. The literal JSON sidecar reached `38,241.8 req/s` for the same
  request count and concurrency. This is not a Node comparison and is not a
  general application claim; it isolates the fixed cost that B05-T01A-R2A
  removes and proves that the optimizer is now targeting the dominant cost
  rather than the HTTP transport.

  **First stable Request-slot proof (2026-08-27):** the eligible form now also
  includes `sendText(res, req.path)`. Its sidecar borrows and query-strips the
  native HTTP frame URI directly, so it creates neither a public `Request` nor
  a VJ string object. The real listener fixture confirmed that
  `POST /request-path?ignored=true` selects `frame=1` and returns
  `/request-path`. This intentionally remains a narrow field contract; header,
  body, parameter, and user-derived values continue through the aggregate ABI
  until each has its own equivalence and lifetime proof.

  **First stable header-slot proof (2026-08-27):** the specialized surface now
  also accepts `sendText(res, getHeader(req, "constant-name"))`. The header
  name is emitted as an immutable LLVM global and the frame performs a
  case-insensitive borrowed lookup; no VJ Request, lookup-name string, or
  result string is allocated. The listener fixture proved `frame=1` for
  `POST /request-header` with lowercase `x-trace-id: trace-42`, returned
  `trace-42`, and returned a valid empty `200` body when the header was absent.
  This mirrors the public request-helper behavior while retaining fallback for
  dynamic lookup names and every non-canonical handler shape.

  **GET/HEAD and real health-route proof (2026-08-27):** automatic sidecars
  now apply to GET routes. The direct transport reply keeps the owning request
  method, so its established HEAD behavior remains intact: it emits the
  logical response `Content-Length` but writes no response body. The real
  listener fixture proved `GET /automatic-get` and its HEAD fallback with the
  expected text and headers, while `/fallback` remained `frame=0`. The
  compiler additionally recognizes one explicitly discarded `req.path` read
  before a literal JSON construction; this is a narrow pure-read rule, not a
  general statement-elision pass. Consequently the actual
  `benchmarks/http/vjExpressBenchmarkServer.vj` `/health` handler enters
  `frame=1` and returns the checked JSON body for both GET and HEAD. A
  same-machine 1,600-request/c16 keep-alive, strict-body sample measured this
  real native `/health` route at `22,430.7 req/s` versus the equivalent Node
  Express route at `32,971.6 req/s`. This is a focused route measurement, not
  a whole-app result: the contemporaneous 300-request/c16 mixed harness was
  `2,567.9 req/s` VJ native versus `14,135.6 req/s` Node, because parameter
  routing and request-body JSON remain on the aggregate path. The next route
  lowering work must target those dynamic values rather than claim a general
  framework win from this static health-route result.

  **Structured body-string lowering proof (2026-08-27):** the sidecar
  recognizer now lowers one literal JSON object field of the exact form
  `json.objectGetString(getBodyValue(req), "constant")`, while retaining
  literal companion fields and the normal fallback for every other expression.
  The runtime uses the frame's body and `yyjson` to preserve JSON escaping;
  it mirrors `parseBodyValue` before parsing, so `text/plain` and raw bodies
  remain non-object values and non-string/missing fields become `""` exactly
  as `objectGetString` does. The actual `POST /api/echo` benchmark handler
  now selects `frame=1`; real listener checks covered a JSON string, a
  JSON-looking `text/plain` body, and a numeric body field. On the same
  300-request/c16 mixed harness used by the preceding measurement, native VJ
  improved from `2,567.9 req/s` before this lowering to `9,499.8 req/s`, with
  all 300 strict bodies and keep-alive reuse accepted; Node Express measured
  `15,724.3 req/s` in the latter run. This is still a one-round diagnostic
  sample, not a promotion gate.

  **Tail-parameter lowering proof (2026-08-27):** the restricted source form
  `json.objectSet(payload, "field", getParam(req, "name"))` is now compiled
  to a frame/sink sidecar only for a single terminal route parameter with the
  identical name, such as `GET /items/:id` with `getParam(req, "id")`.
  The immutable route plan preserves registration order and performs the
  terminal-segment match without constructing public `Request.params`.
  It deliberately rejects a mismatched source lookup such as
  `getParam(req, "other")` on `/mismatch/:id`, which remains on the regular
  aggregate path and returns the public-contract empty string. The real native
  listener fixture reported `frame=1` for `/items/:id`, returned
  `{"id":"42","status":"ok"}`, and retained the mismatched route's
  standard `{"value":""}` result. Route-pattern overlap checking was also
  narrowed from any earlier parameter route to actual compatible terminal
  prefixes, so unrelated `/items/:id` and `/mismatch/:id` registrations no
  longer suppress each other. A one-round c16/300 mixed diagnostic sample
  measured native VJ at `17,040.4 req/s` and Node Express at `15,324.2 req/s`;
  it is evidence that this precise mixed route set benefits, not a general
  framework claim. Repeated c1/c16/c64, middleware, multi-parameter, and
  generic-object cases remain required before closing B05-T01A-R2A.

- **Root-cause correction for B05-T01A-R2A — the first inline mechanism is real,
  but the product hot path still crosses the managed boundary.**
  The native app compiler intentionally declares imported stdlib functions as
  external and links the prebuilt `libvj_stdlib_native.o` afterwards. LLVM O3
  therefore cannot see the bodies of the ordinary response chain
  `sendJson -> stringifyValue -> serverReply`. VJ also has an IR inlining
  component. The inline pass now has a guarded same-module, straight-line,
  void direct-call implementation and is wired into O2/O3, but it does not
  yet cross module boundaries or inline result-producing, closure, or managed
  object regions. B05-T01A-R2A must therefore continue with a guarded,
  cross-module inline-region mechanism (or equivalent LTO bitcode linkage)
  plus a managed handler entry contract. Do not claim a route
  frame adapter alone as ordinary Express specialization: it leaves the whole
  generic stdlib chain intact. Required proof adds: emitted IR shows the
  eligible response chain as a single region with no external stdlib call at
  the hot site; generic, async, reflective, and escaping calls retain their
  external ABI fallback; listener semantics and the existing c1/c16/c64 gates
  remain green.

  **Inline pass implementation proof (2026-08-30):** the optimizer now
  exposes the inline pass as an executable O2/O3 pass, and its implementation
  performs only a strict same-module direct-call transformation for a
  single-block, straight-line, void callee. The build and non-formatter test
  aggregate passed after the change, and VM/native parity remained green.
  This closes the former stub/registration gap; it does not close
  B05-T01A-R2A because imported stdlib bodies, non-void results, closures, and
  managed Request/Response values still need a separately verified
  representation.

  **Initial LTO transport proof (2026-08-27):** release builds now emit the
  target-matched `libvj_stdlib_native.bc` alongside the normal object bundle.
  With `VJ_NATIVE_STDLIB_LTO=1`, an optimized executable emits its application
  unit as bitcode and invokes the native linker in full-LTO mode; normal and
  development builds retain the `.o` default. The LLVM backend now writes the
  target data layout into serialized bitcode, which was required for
  `ld64.lld` to accept it. The real `vjExpressBenchmarkServer.vj` executable
  linked through this path and returned the expected `/health` payload. This
  proves the integration boundary only, not a throughput gain; the required
  repeated c1/c16/c64 comparison and emitted-call audit remain open.

  **Controlled LTO comparison — 2026-08-30:** one macOS ARM64 shape round at
  c16/100 completed all Node/VJ lanes. The LTO native executable measured
  `23,543.95 req/s` with `401.57 ms` readiness; the ordinary object native
  executable measured `24,928.85 req/s` with `936.61 ms` readiness in the
  adjacent run. Because the native route plan handles this workload before
  the generic `sendJson` chain, the pair does not prove cross-module inlining
  or a throughput gain; the startup values are also single-process samples
  with page-cache variance. It is not release credit: c1/c16/c64, repeated
  rounds, cold-filesystem runs, emitted-call inspection, and a workload that
  forces the generic managed chain remain open. The LTO flag stays explicit
  and opt-in.

  **Generic-chain isolation — 2026-08-30:** the same shape workload was
  repeated at c16/100 with `BENCHMARK_NATIVE_ROUTE_PLAN=0`, forcing the
  ordinary managed Request/Response path. LTO measured `11,736.92 req/s`
  (`868.16 ms` readiness) and ordinary object measured `11,891.73 req/s`
  (`357.33 ms` readiness). The near-identical throughput proves that LTO is
  not reaching the hot region: the handler still enters closure/VM generic
  dispatch, so the linker cannot see a managed execution graph to optimize.
  The next owner is the ordinary handler's managed native-tier/closure entry
  contract; do not credit LTO or route-plan results as a generic Express win.

  **Closure call-site cache follow-up (2026-08-30):** the generic two-argument
  dispatch builtin now caches a validated closure-to-tier plan per VM owner
  thread and reuses the baseline/native entry when its closure, module, and
  code identities remain stable. A one-round macOS ARM64 c16/300 diagnostic
  run with `BENCHMARK_NATIVE_ROUTE_PLAN=0` completed all response checks and
  measured Node Express at `14,225.4 req/s`, VJ source at `2,353.3 req/s`, and
  VJ native at `2,137.5 req/s`. This confirms semantic safety and that the
  change is on the exercised generic path, but the single round shows no
  product win; the remaining dominant cost is the managed dispatcher and
  dynamic Request/Response execution graph, not only callable lookup.

  **AOT ABI audit — 2026-08-30:** the emitted macOS ARM64 executable was
  inspected with `nm` and targeted disassembly. It contains application
  symbols `_health`, `_echo`, and `_buildApp`, but the HTTP handler symbols use
  the lowered `(request_frame, response_sink)` ABI. Ordinary handlers still
  arrive as managed VJ closures and therefore cannot safely be rebound to
  those addresses: tagged `VjValue` arguments, frame pointers, GC roots,
  allocation, exceptions, and deoptimization are different contracts. This
  rules out “AOT symbol exists, so generic closure dispatch is solved” as a
  root-cause conclusion. B05-T01A-R2A remains open for the explicit
  managed-handler entry contract and its real generic-listener proof.

  **Integrated listener dispatch-boundary audit (2026-08-30):** source tracing
  confirmed that the raw dispatch callback is used by the VM-less AOT/native
  executable path; the VM source network backend already uses
  `vj_vm_call_value`. A cross-link VM bridge was not retained because it would
  make the native-link archive depend on VM-only symbols without changing the
  AOT hot path. B05-T01A-R2A remains open for continuous AOT managed-handler
  lowering and generic runtime-call elimination; no performance credit is
  assigned by this audit.

  **ReleaseFast control sample (2026-08-30):** a clean c16/100 one-round run
  measured Node Express `10,166.6 req/s`, VJ source Express `13,778.6 req/s`,
  and VJ native Express `24,788.3 req/s`; raw-frame controls measured Node
  `18,069.7 req/s` and VJ `25,896.7 req/s`. This confirms the listener/native
  frame path is not the current bottleneck, but it is not sufficient to close
  the product performance task. Multi-round same-semantics managed-handler
  measurements remain required.

  **Native-tier cold-start correction (2026-08-30):** enabling the native tier
  had disabled the installed semantic pack and retained IR for every module at
  process startup. A root-path fix restores the pack/cache path and retains IR
  only when the promotion provider is actually called. With a fresh cache, the
  source probe measured about `3,079.6 ms` to application readiness before the
  fix. The isolated fresh-cache run after the fix loaded the semantic pack in
  `56.5 ms`, rebuilt only the application entry, reached readiness in about
  `181.9 ms`, and measured `11,593.2 req/s` at c16/100. The same run measured
  Node Express `8,339.5 req/s` and VJ native frame execution `23,789.2 req/s`.
  The dedicated real VM promotion gate passed at 1,000 calls with managed-ABI
  rejection telemetry. This is startup-regression evidence, not closure of
  B05-T01A-R2A or generic managed-handler parity; formatter remains outside
  the line.

  **Startup-versus-serving attribution (2026-08-30):** a real one-round
  c16/1,200 HTTP run passed all status/body assertions. Node Express reached
  application readiness in `94.9 ms`, VJ source in `1,016.7 ms`, and the
  already-built VJ native executable in `407.5 ms`. Serving throughput was
  Node `24,777.6 req/s`, VJ source `24,791.4 req/s`, and VJ native
  `54,975.4 req/s`. The result attributes the remaining Node gap to VJ process
  startup and initialization, not the request dispatch loop; it is one
  diagnostic round and does not close the multi-round/cold-filesystem gate.
  Formatter remains outside the line.

  **Application link-closure correction (2026-08-28):** prebuilt-bundle
  classification had also treated every resolved path containing `/express/`
  as a stdlib module. An application module such as
  `tests/express/routerImportedDirectReturnHelper.vj` was consequently emitted
  only as an external declaration and failed the final native link. The
  classifier now recognizes the actual `stdlib/` ownership boundary instead.
  A permanent native pipeline regression builds and runs an imported Express
  route wrapper at O2. Split-TU compilation exposed a second linked defect:
  module codegen emitted a qualified entry symbol but runtime initialization
  called bare `main`; split initialization now calls the same qualified symbol
  that codegen emits. Both folded and `VJ_NATIVE_SPLIT_APP=1` builds of the
  route fixture link and execute. This closes link-closure correctness for the
  regression shape, not the larger cross-module inline-region or ordinary
  handler-lowering tasks.

- **Root-cause measurement correction — L5 instruction accounting (2026-08-27).**
  The native backend had emitted a `vj_l5_native_tick` call before every IR
  instruction for all AOT artifacts. Exact instruction counting is required by
  the isolated L5 capability worker, but is not an ordinary server semantic.
  The compiler now makes it an explicit `exact_instruction_budget` mode used
  only by that worker; ordinary executables omit those calls. The L5 worker
  also now retains its string/array/object wire ABI closure explicitly rather
  than relying on incidental archive extraction. `zig build test-l5` passed
  19/19 after the change. On the c16/800 three-round native Express fixture,
  mean RPS moved only from 1192.3 to 1219.8 (about 2.3%). This is evidence that
  exact L5 accounting was real avoidable overhead, but not the primary Node
  gap. Do not keep optimizing tick placement as the main throughput strategy;
  the next owning boundary is the dynamic Request/Response + JSON representation
  and the per-call root/boxed-value ABI.

- **Request-local argument-root correction (2026-08-27).** Integrated HTTP
  dispatch already owns aggregates allocated during a request through its
  thread-local request scope. The native argument-root routine now recognizes
  those request-local boxed objects and dynamic handles, so nested stdlib calls
  do not redundantly acquire the process-wide argument-root mutex for a value
  that is live until the callback returns. Values that escape still use the
  existing stored, returned, or async ownership mechanisms. `test-native-pipeline`
  completed all `273/273` cases and the ReleaseFast build passed. A one-round
  c16/800 real-listener comparison measured `1227.2 req/s`, adjacent to the
  post-L5 `1219.8 req/s` mean; this is deliberately recorded as an ownership
  correctness reduction, not a competitive throughput claim. The ordinary
  Request/Response route still remains roughly thirty times behind the raw
  frame/sink lane, so the next work must compile eligible ordinary handlers to
  a source-compatible frame/sink execution region rather than continue tuning
  root bookkeeping.

- **Request-scope escape classification correction (2026-08-27).** The native
  runtime had used `native_async_value_is_registered` as an escape predicate,
  but that function answered whether a value *could* be rooted asynchronously,
  not whether it actually had an entry in the async-root table. Consequently,
  every request-local dynamic array/object was treated as escaped, and every
  aggregate function return was promoted to a process-wide returned/stored
  root. The runtime now separates trackability from `has_root`; request-local
  synchronous aggregate returns stay owned by their request scope, while real
  async registration and persistent storage still promote at their explicit
  escape boundaries. A real native listener with the route plan disabled
  exercised the ordinary aggregate Request/Response path for 90 mixed
  requests: before the correction it promoted `3,867` boxed values and marked
  `330` arrays plus `750` objects escaped, with `0.093 ms` average dispatch;
  after it reclaimed exactly those values at request end with zero promotion or
  escape, and dispatch averaged `0.059 ms`. ReleaseFast build passed. The
  dedicated C++ runtime test lane remains blocked on this host by a missing
  target `libsodium.a` vendor artifact; a native async fixture reached its
  timer and Promise continuation but did not terminate within the bounded
  run, so async-shutdown behavior is explicitly not claimed by this evidence.
  The next allocator task is now a real region allocator for these proven
  non-escaping request values, not another global-root cache.

- **Node-style event-loop liveness correction (2026-08-27).** The libuv
  wakeup `uv_async_t` is runtime-internal scheduling plumbing, but it remained
  referenced and therefore kept `uv_loop_alive()` true forever. Native
  `eventLoop.drainUntilIdle()` could execute an async timer continuation and
  still spin in `UV_RUN_ONCE`. The wakeup handle is now unreferenced after
  initialization: it can wake active work but no longer counts as user-visible
  liveness, matching Node's distinction between internal handles and pending
  application work. ReleaseFast build passed; native
  `testAsyncReturnsPromise.vj` printed `ASYNC_RETURNS_PROMISE_OK` and exited,
  and native `testAsyncMainDrain.vj` printed `ASYNC_MAIN_DRAIN_OK` after its
  real timer. This is event-loop correctness and shutdown evidence, not a
  server-throughput claim.

- **Aggregate baseline separation (2026-08-27).** The canonical Node/VJ HTTP
  benchmark now accepts `BENCHMARK_NATIVE_ROUTE_PLAN=0` and records the chosen
  mode, so the dynamic Request/Response baseline is no longer conflated with
  compiler sidecars. In one c16/300 diagnostic run with the route plan off,
  Node Express measured `14,884.4 req/s` and native VJ measured
  `7,438.7 req/s`, with every request accepted and keep-alive reused `285`
  times. The native profile reported `12,897` boxed values, `1,100` arrays,
  and `2,500` objects reclaimed across 300 request scopes, with zero promoted
  or escaped aggregates. This is a one-round directional result, not a Node
  competitiveness closure, but it proves the remaining approximately 2x gap
  is in allocation/call/JSON execution rather than root retention or HTTP
  transport. Repeated c1/c16/c64 plus a real request-local region allocator
  remain required.

- **Bounded request-local allocation reuse (2026-08-27).** The first safe
  nursery step now reuses fully released dynamic-array/object pairs on the
  owning native worker. Each per-thread pool is fixed at 32 arrays and 32
  objects; it accepts only small backing stores (arrays up to 256 slots and
  objects up to 64 slots), resets every value ownership record and owned field
  name before reuse, and releases the bounded retained storage at thread exit.
  Request-end escape checks still run before recycling: any value referenced
  by stored, returned, argument, or async roots stays in the process registry
  and cannot enter the pool. A ReleaseFast real listener with route-plan
  specialization disabled exercised the ordinary aggregate handler for 300
  mixed requests at c16: it reclaimed 1,100 arrays and 2,500 objects, recycled
  all of them, then reused 1,098 arrays and 2,497 objects; promotion and escape
  counters stayed zero and all strict response/keep-alive assertions passed.
  The same one-round run measured native VJ at 7,551.2 req/s versus Node
  Express at 14,386.6 req/s. This proves the allocation reuse boundary is
  active and escape-safe for this workload; it does not close the remaining
  generic handler, JSON, worker-topology, or repeated-matrix work.

- **Persistent-global escape boundary correction (2026-08-27).** Enabling
  request-local reuse exposed a latent native ownership bug: an aggregate
  assigned to a module-level variable was stored as a raw LLVM global word,
  so request teardown could recycle the value while later requests still
  referenced it. Arrays also proved that promoting only the root handle was
  insufficient—their request-owned boxed string children were subsequently
  reused as HTTP metadata. Native global aggregate stores now lower through
  `vj_native_global_store`, which atomically replaces the slot ownership,
  promotes the complete reachable dynamic/boxed graph, records every promoted
  child in stored-root metadata, and releases the previous global ownership.
  Runtime shutdown releases these global roots before evaluating the ordinary
  stored-root barrier. The focused
  `make check-native-request-scope-global-escape` gate builds a real
  ReleaseFast listener and verifies boxed JSON plus dynamic string arrays
  across intervening requests; it passes with both boxed promotion and array
  escape telemetry. The ordinary c16/300 route-plan-disabled regression still
  reclaimed 1,100 arrays and 2,500 objects with zero escapes and measured
  7,919.9 req/s versus Node Express 15,667.5 req/s in one diagnostic round.

- **Repeated concurrency-shape diagnosis (2026-08-27).** The canonical
  harness now accepts `BENCHMARK_CONCURRENCIES` and emits grouped per-runtime
  means/minima/maxima instead of requiring separate one-point invocations. A
  two-round, 300-request, ReleaseFast diagnostic matrix with ordinary-handler
  route specialization explicitly disabled measured VJ native Express at
  `6,874.4 / 8,707.8 / 9,127.2 req/s` for c1/c16/c64, versus Node Express at
  `7,755.9 / 15,781.2 / 14,787.7 req/s`: ratios of `0.886 / 0.552 / 0.617`.
  In the same process model the direct VJ frame/sink lane measured
  `14,419.9 / 46,722.1 / 38,983.3 req/s`, versus Node raw HTTP at
  `11,347.8 / 27,343.3 / 22,658.8 req/s`: ratios of
  `1.271 / 1.709 / 1.720`. This falsifies listener/transport throughput as the
  dominant remaining blocker and shows that request-local aggregate reuse did
  not remove the public dynamic Request/Response, generic call, and JSON
  execution tax. Native main-to-listener remained `0.903-2.574 ms`; one outer
  c1 ready observation was `905.9 ms`, so outer process readiness and internal
  runtime startup remain separate metrics. The run is a diagnostic shape, not
  a promotion gate: two rounds and 300 requests leave visible c64 variance.
  The next throughput work must make ordinary source compile to the equivalent
  fixed frame/sink region, including cross-module stdlib visibility, rather
  than continue transport or allocator micro-tuning. Formatter was not run.

- **Compiler-owned JSON shape-plan checkpoint (2026-08-27).** The preceding
  matrix explains why isolated optimizations did not close the gap: raw VJ
  already exceeds raw Node, while the ordinary handler still reconstructs
  dynamic `Request`, `Response`, JSON objects, and generic cross-module calls
  for every request. The native compiler now recognizes a strict synchronous
  JSON-object region and emits one immutable field plan whose supported value
  sources are literals, body string fields, a matching terminal route
  parameter, the request path, and constant-name headers. The runtime executes
  that plan directly against the borrowed request frame and response sink;
  unsupported, async, reflective, middleware, escaping, and mismatched
  parameter handlers retain the aggregate fallback. This replaces a growing
  collection of syntax-specific JSON helpers with one stable-shape mechanism.
  The route planner was also corrected to match verified terminal-parameter
  sidecars by their actual HTTP method instead of hard-coding GET, while
  preserving HEAD-to-GET dispatch.

  The independent `make check-native-http-json-shape-plan` gate builds and
  starts a real optimized listener. `POST /combined/:id` was observed as
  `frame=1` and returned exact results for a JSON string field, wrong content
  type, a non-string body field, and a missing header. A handler reading the
  wrong parameter name remained outside the plan and returned the public API
  fallback value. ReleaseFast build and the focused gate pass; no throughput
  promotion claim is made until this generalized shape is included in the
  repeated c1/c16/c64 multi-workload matrix. Formatter was not run.

- **Repeated JSON shape and middleware-plan checkpoint (2026-08-28).** A
  three-round, 800-request ReleaseFast matrix confirmed that the generalized
  JSON shape plan is not a one-route artifact. At c1/c16/c64, VJ native
  measured `16,487.4 / 38,055.2 / 36,548.7 req/s`, versus Node Express
  `11,956.7 / 26,088.8 / 24,843.5 req/s`; VJ p99 means were
  `0.153 / 1.603 / 5.464 ms`, versus Node `0.246 / 5.893 / 31.576 ms`.
  This proves the current three-route stable-shape workload, not general
  Express superiority.

  A new `BENCHMARK_WORKLOAD=middleware` lane then exposed two root defects.
  First, VM fixed-arity dispatch copied three or four handler arguments but
  always invoked the target with arity two, so real middleware received no
  callable `next` value and failed with `TYPE_ERROR: Can only call functions`.
  `native_call_fn_fixed` now passes its actual fixed arity, and the existing
  callback-arity regression was repaired so it executes under the current
  `Router` type contract. Second, the native route planner rejected every
  non-empty global middleware chain, forcing otherwise eligible handlers back
  through the aggregate path. Before correction, the middleware lane measured
  only `1,238.7 / 1,237.0 / 1,259.5 req/s` at c1/c16/c64, while Node measured
  `12,360.1 / 26,210.5 / 24,793.6 req/s`.

  The compiler now records an exact `next()`-only middleware as an immutable
  transparent-plan entry. The route planner removes a chain only when every
  entry proves that shape; middleware with reads, writes, conditions, errors,
  response effects, captures, or missing `next()` remains on the full
  aggregate path. After this correction, the repeated middleware lane measured
  VJ native at `17,184.3 / 36,147.3 / 59,108.2 req/s`, versus Node Express at
  `11,584.7 / 22,078.8 / 22,878.2 req/s`. The c16 VJ range
  (`28,923.3-40,681.8`) still shows variance, so these numbers remain
  diagnostic rather than a release threshold. The independent
  `make check-native-http-middleware-plan` real-listener gate proves a
  transparent global middleware retains `frame=1`, while an observable
  route-local middleware remains `frame=0` and runs on every request.
  Formatter remains outside this test line.

### VJ-ENG-B08-T12 — VM-owned page heap and reproducible default tier

- [x] Reproduce and fix cross-VM object destruction and byte-accounting
  interference.
- [x] Give each VM explicit heap ownership and collect only its objects.
- [x] Allocate small managed objects from 64 KiB aligned bump pages and retain
  direct allocation for objects larger than 4 KiB.
- [x] Replace per-small-object global hash registration with a page-local exact
  object-start bitmap and an O(1) page-base index.
- [x] Enable the baseline tier by default, retain
  `VJ_VM_BASELINE_TIER=0` as the explicit opt-out, and make the comparison
  harness set and record the tier state.
- [x] Verify VM regression `110/110` on macOS arm64 and Linux x86_64.
- [x] Run a clean final-code three-round ReleaseFast c16/3000 comparison: Node
  Express `36,748.9`, VJ source `18,428.7`, VJ native `48,259.1`, Node raw
  `48,758.9`, and VJ raw `55,839.8 req/s`.
- [x] Re-sample the saturated source listener. Object registration is no
  longer a leading owner; compiled-call transitions, global binding access,
  and interpreter bridges select the next batch.

The earlier approximately `5.8k req/s` runs are diagnostic-only evidence: one
proved the baseline tier was disabled in a clean environment, and another hit
a stale listener on port 39222. Neither is a valid post-change comparison.
Formatter was not run.

### VJ-ENG-B08-T13 — Lightweight compiled calls and stable global cells

- [x] Add a RED contract proving baseline child execution must not publish a
  generic interpreter call frame.
- [x] Replace successful baseline-to-baseline frame push/pop with a VM-owned
  lightweight frame chain.
- [x] Relocate all active lightweight slot windows when the value stack grows
  and retain direct-call closures as GC roots.
- [x] Materialize a generic frame only on deoptimization and preserve the
  existing interpreter resume contract.
- [x] Remove stale slot restoration at closure and synchronous-native return
  boundaries after a real listener reproduced slot-window corruption.
- [x] Add a three-level compiled-call regression, retain lightweight frames in
  runtime-error stack traces, and pass VM `112/112` on macOS arm64 and Linux
  x86_64.
- [x] Move global values into stable VM-lifetime cells and let baseline
  load/store hit those cells directly across hash-table growth.
- [x] Complete a real c16 mixed listener proof at `3000/3000` requests.
- [x] Reject preoccupied benchmark ports before process startup so stale
  listeners cannot contaminate evidence.
- [x] Run clean three-round c16/3000 measurements and record no performance
  credit: `18,422.2` after lightweight frames and `18,397.6 req/s` after stable
  cells versus the preceding `18,428.7 req/s`.
- [x] Encode per-call-site metadata for `BC_CALL`/`BC_CALL_W`, record
  hit/miss and monomorphic-to-polymorphic target state, cache validated direct
  closure and synchronous-native targets, and retain every cached heap target
  as a VM GC root.
- [x] Prove the call-site feedback slice with direct, dynamic, polymorphic,
  native, and post-GC RED/GREEN contracts; pass macOS arm64 and Linux x86_64
  VM acceptance at `113/113`.
- [x] Run a five-round same-binary c16/3000 diagnostic A/B. Feedback improves
  VJ source from `18,931.5` to `19,491.8 req/s` (`+2.96%`) while Node remains
  effectively unchanged at `37,590.5` versus `37,615.9 req/s`.
- [x] Add a validated per-call-site child activation plan containing the
  installed code, module, slot/local counts, and bytecode entry; rebuild it on
  target/code replacement and prove direct and dynamic hot calls consume it.
- [x] Falsify activation metadata lookup as the throughput owner. Five-round
  c16/3000 warm means are `19,262.1` without plans and `19,295.1 req/s` with
  plans (`+0.17%`, no performance credit). The optimized path must remove the
  child activation rather than prepare it faster.
- [ ] Eliminate repeated `baseline_tier_invoke` child-activation construction
  and tier crossings with a feedback-driven cross-function optimizing tier;
  add managed-type specialization, stable-call inlining, escape analysis, and
  explicit deoptimization metadata. The call-site cache alone is not this
  tier.
- [x] Re-run Linux x86_64 VM acceptance for this combined slice (`113/113`).
- [ ] Re-run Linux x86_64 real-listener acceptance for this combined slice.

Checkpoint 2026-08-29: an Arm64 ReleaseFast real listener with nested
mid-tier enabled exposed and then passed a 300-request/concurrency-16 stress
run after fixing the stale `x20` VM-slot base following reentrant calls and
allocations. This is macOS stability evidence; the Linux listener checkbox
remains open.

Formatter is outside this batch and was not run.

### VJ-ENG-B05-T01B — Request-local boxed-string nursery experiment — rejected

- [x] Run the bounded short-lived `VjString` request-pool experiment.
- [x] Reproduce the native composite-object regression introduced by the
  experiment.
- [x] Roll back the experiment; do not assign performance or parity credit.
- [ ] Replace per-request boxed-value/object tracking and destruction with an
  ownership design that preserves composite-object and array semantics.

The experiment is rejected because it changed ownership behavior and broke the
composite-object contract. Formatter remains an independent lane and was not
run.

### B02/B06 startup boundary checkpoint — 2026-08-30

- [x] Allow validated linked-bytecode reuse when the optional native tier is enabled; native promotion remains lazy and no longer invalidates the startup execution image.
- [x] Route `run_local.sh` and `run_local_full.sh` through the standalone `bin/vj-server` host for linked VJBlog artifacts; keep compiler-service and migration under the development CLI.
- [x] Verify the real linked VJBlog server path: no compiler-core dependency, unprovisioned-schema fail-closed behavior, provisioned `/health` 200, JWT/data-plane contract, startup trace, and clean shutdown.
- [x] Add the native-tier warm-cache regression to the aggregate-pack gate; `VJ_VM_NATIVE_TIER=1` still reuses the linked execution image without semantic-analysis re-entry.
- [x] Retain validated read-only `.vjbc` code/string/metadata sections through module lifetime, with one owner-controlled unmap and unchanged heap-backed deserialization fallback.
- [ ] Implement the versioned VJ startup image described in the Node-derived architecture plan; bytecode/module packs remain compile artifacts, not serialized VM state.
- [ ] Add equivalent Node/VJBlog spawn-to-listener and first-health measurements after the launcher, compiler-service, and backend phases are reported separately.

Single-file backend embedding checkpoint — 2026-08-30:

- [x] Embed the network backend archive in the ReleaseFast application runtime
  and retain the dynamic loader only as the development/plugin fallback. The
  direct ABI reference prevents the linker from discarding the provider.
- [x] Verify the real linked VJBlog listener with the embedded backend:
  `vj-server` exports `vj_network_backend_get_api`, has no network-backend
  `dlopen` phase in the startup trace, and reached `/health` 200 in about
  `0.73 s`; artifact, VM, and module load together were about `21 ms`.
- [x] Repeat the same ReleaseFast linked-artifact probe five times: internal
  listener readiness was `18.5–21.6 ms`, artifact load was about `4.9 ms`,
  module load was about `3.7 ms`, and every `/health` request returned 200.
- [ ] Add the corresponding controlled Node/VJ spawn-to-listener rounds and
  complete the versioned relocatable startup-image implementation. This
  checkpoint is a root-cause improvement, not a claim of Node parity.

Native-link self-containment correction — 2026-08-30:

- [x] Keep emitted native executables independent from compiler-host startup
  trace symbols. `vj_native_net.cpp` now calls the private native C trace ABI;
  after rebuilding the artifact, VM/native parity passed all 19 fixtures and
  `zig build test` passed, including the 275-test native pipeline.
- [ ] Do not treat this correction, read-only `.vjbc` mapping, or the linked
  module pack as a V8 startup snapshot. A versioned VM heap image with a
  deserialize-main hook, capability invalidation, and clean-process restore
  remains open.

Real fast-launcher acceptance passed on 2026-08-30: the first disposable
database run reached backend/frontend readiness in `6.588/6.929 s`, while a
repeated run reusing the compiler service and linked artifact reached
`0.420/0.748 s`. The gate also covered unchanged artifact identity, stale
identity recovery, and owned service termination recovery. These values are
launcher evidence only and do not close the Node comparison or startup-image
task.

Formatter is outside this batch and was not run.

### Startup tier-boundary falsification checkpoint — 2026-08-30

### Module publication complexity correction — 2026-08-30

Startup tracing isolated the cold VM gap to module publication: the old path
rescanned all bytecode for every private function candidate. A single linear
scan now indexes referenced global-name constants, making publication checks
constant-time by name index. The rebuilt real linked VJBlog listener measured
publication at about `18 ms` and total module load at `33 ms`, versus about
`1.545 s` and `1.56 s` before; `/health` returned 200. `zig build test-vm`
remains `161/161`. This closes one load-complexity defect, not startup-image or
Node parity. Formatter remains outside this batch and was not run.

The first attempt to apply baseline eagerly inside the general
`vj_vm_call_value()` path was rejected by the existing lazy-compilation
contract (`test-vm` failed because a feedback fixture compiled before its
expected threshold). A second attempt to normalize direct `BC_CALL_W` calls
to a callee-on-stack ABI was rejected by the real linked listener: the network
worker callback path reproduced a `value_stack_grow` pointer overflow while
crossing `vj_vm_call_value -> baseline_tier_invoke -> baseline_call_value`.
Both changes were removed; `zig build test-vm` returns `161/161` and
`git diff --check` passes. The evidence closes neither startup performance nor
the startup-image task; it establishes that initialization/host callbacks
need a dedicated, relocatable startup execution contract rather than a global
eager baseline switch. Formatter remains outside this batch and was not run.

### Startup initializer boundary checkpoint — 2026-08-30

The linked application runner now uses the existing interpreter child-frame
boundary directly for indexed, zero-argument module initializers when the
native tier is disabled. This removes the general callable adapter from the
startup-only path without changing `vj_vm_call_value()` or host callback ABI.
`zig build test-vm` remains `161/161`; a rebuilt real linked VJBlog listener
returned `/health` 200 with the direct path. The measured initializer phase
fell from approximately `1.676 s` to `1.589 s` in the paired local probe, but
listener readiness remained approximately `2.89 s`; this is a bounded startup
boundary improvement, not Node parity. The versioned relocatable startup image
remains the primary owner task. Formatter remains outside this batch and was
not run.

### Node/V8 startup-image contract adopted — 2026-08-30

The startup-image design follows the relevant Node/V8 mechanism directly:
capture only relocatable VM heap/module state; restore external resources
through explicit deserialization hooks. Socket/file handles, host callbacks,
event-loop watchers, task executors, time, randomness, and other process-owned
state are not snapshot payloads. VJ restore must invalidate capabilities before
rebinding them and must create a fresh event loop/host boundary. The loop and
callback boundary remains non-reentrant, matching libuv's ownership model.
This contract prevents a bytecode pack or raw pointer dump from being treated
as a startup snapshot and is the acceptance boundary for the open versioned
startup-image task. Formatter remains outside this batch and was not run.

### VJ-ENG-B09-T06 — Reuse compiled route metadata for parameter extraction — 2026-08-29

- [x] Carry the matched route index through `RouteMatchResult` so dispatch can
  consume the registration-owned pattern metadata.
- [x] Extract ordinary static/parameter route values from cached segments and
  preserve the original source string for generic-pattern fallback.
- [x] Pass Express stress, nested-router stress, route-info, and flattened
  nested-router runtime fixtures. Existing duplicate-param/regex fixtures that
  fail during semantic analysis remain separate pre-existing test debt.
- [ ] Complete the valid route-corpus and randomized listener verification.
  The route-automaton implementation is structural at this checkpoint and has
  no general Node throughput credit until that verification is complete.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T05 — Registration-time ordinary route automaton — 2026-08-29

- [x] Extend `RoutePatternInfo` with registration-owned segment storage for
  ordinary static/parameter routes.
- [x] Compile multi-segment routes without regex, optional, or wildcard syntax
  once during router construction and match them with cached segment metadata
  at request time.
- [x] Preserve the general matcher for regex, optional, wildcard, and embedded
  parameter patterns; no precedence or backtracking compatibility path was
  changed.
- [x] Pass the focused stress, nested-router stress, router, and route-info
  fixtures. The historical regex and cross-module fixtures remain blocked by
  pre-existing semantic errors before execution and are not counted as
  automaton failures.
- [ ] Rework the cache into a lower-allocation automaton that also supplies
  parameter extraction, then verify it against the complete valid route corpus
  and randomized real listeners. The current two-round c16 diagnostic measured
  source `2,835.8 req/s` and therefore receives no general throughput credit.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T04 — Compiled route-segment fast paths — 2026-08-29

- [x] Add a registration-compatible static-segment path that compares the
  complete segment instead of recursively interpreting one character at a
  time.
- [x] Add a complete unconstrained `:parameter` segment path with the same
  non-empty-value contract; retain recursive matching for embedded,
  constrained, wildcard, and backtracking patterns.
- [x] Pass Express and nested-router stress verification. A real listener trace
  contains no `matchSegmentPatternFrom` sampled execution for the benchmark
  workload, proving the common route shape no longer enters the recursive
  matcher.
- [x] Record diagnostic evidence: the two-round c16 source lane measured
  `2,843.0 req/s` (Node/Express `18,841.1 req/s`) after the preceding wrapper
  and accessor boundary fixes. This is directional evidence only; no broad
  Node-competitive credit is assigned.
- [ ] Compile route patterns into a reusable route automaton/regex-like plan at
  registration time so complex patterns also avoid per-request VJ recursion.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T03 — Remove zero-semantic request/router wrapper activations — 2026-08-29

- [x] Inline the request transport-header accessor at its real call sites so
  header reads enter the JSON accessor directly; no compatibility path or
  alternate transport implementation was added.
- [x] Remove the router-core accessor chain from the hot method/path/base-url/
  index reads by preserving the same bounds contract and reading the route
  record directly.
- [x] Pass the Express stress and nested-router stress suites. The rebuilt
  split image reused unchanged dependencies and rebuilt only the changed
  Express modules.
- [x] Record real-listener diagnostic evidence: source throughput increased
  from `2,409.7` to `2,736.4 req/s` (`+13.6%`) in the paired two-round c16
  shape workload. The trace confirms the removed `transportHeaderValue`
  activation is absent.
- [ ] This is not yet a general compiler inlining solution and receives no
  broad Node-competitive credit. The next root task is compiler-owned
  multi-function region formation, so equivalent pure wrappers do not require
  repeated source-level deletion.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T02 — Cross-module guarded array-leaf inline checkpoint — 2026-08-29

- [x] Lower `std.array.getAt` through the language-owned array access path while
  retaining the public negative-index rejection contract.
- [x] Decode the real lowered wrapper shape and emit a guarded array read at
  cross-module baseline call sites. The trace records `inlined: true` for the
  hot `stdlib/std/array.vj::getAt` sites and `child_executions: 0` for the
  callee.
- [x] Pass the focused Express stress and C++20 runtime regressions. The
  observed runtime acceptance is `7782/7782`.
- [ ] Do not assign general source-tier throughput credit yet. The same
  two-round c16 listener diagnostic measured Node/Express `18,658.9 req/s`, VJ
  source `2,385.4 req/s`, and VJ native/AOT `45,695.6 req/s`; the source gap
  remains approximately one order of magnitude. The next owner slice is the
  continuous managed handler-region path, including string operations and
  frame/value boundaries, rather than another isolated array wrapper.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T01 — Mid-tier coverage RED checkpoint — 2026-08-29

- [x] Run the existing feedback-consuming SSA/mid-tier against the real
  Express listener rather than treating compiler presence as coverage. With
  `VJ_VM_MID_TIER=1`, the two-round c16 listener completed successfully but
  VJ source measured only `930.5 req/s` versus Node/Express `18,588.3
  req/s`; VJ native/AOT measured `46,537.8 req/s`.
- [x] Inspect the source tier trace after the shared array-index lowering.
  The hottest sampled functions still show thousands of child executions;
  `std.array.getAt` reached `4096` executions with `3949` child executions,
  while stable call sites still report `inlined=false`. The trace contains no
  deoptimizations, so this is coverage/topology failure rather than a guard
  failure.
- [ ] Do not enable the current mid-tier as a product default. Its current
  function-level compiled calls still cross the baseline invocation boundary
  and add compilation/rejection cost without a continuous Express region.
  The next implementation must make a stable callee part of the caller's
  compiled region, with exact frame state and a measured fallback.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T02 — Shared array-index lowering checkpoint — 2026-08-29

- [x] Replace the hot `std.array.getAt` implementation's native length/get
  wrapper with the language index operation, while retaining the public
  contract that rejects negative indices. This routes VM and AOT through the
  existing `BC_A_GET` / `IR_ARRAY_GET` ownership instead of introducing a
  VM-only builtin ABI.
- [x] Rebuild the real host artifact and pass `test-express-stress` plus the
  C++20 runtime suite (`7277/7277`). Formatter remains outside this batch.
- [x] Re-run the real listener shape at c16, 400 requests, two rounds:
  Node/Express `18,417.9 req/s`, VJ source `2,676.5 req/s`, VJ native/AOT
  `46,288.8 req/s`. The source/native split remains; no general performance
  credit is assigned.
- [ ] Treat this as a rejected micro-optimization for the source gap. The
  remaining owner is VM request-region execution: eliminate repeated managed
  frame/value transitions and child activations across the router/middleware
  chain, then add representation feedback and an optimizing tier. Do not
  continue adding isolated wrapper-specific builtins without a cross-tier
  lowering and controlled listener credit.

Formatter is outside this batch and was not run.

### VM worker cached-tier execution diagnostic — 2026-08-29

- [x] Route the source VM native-worker's stable closure handler through the
  existing validated native/baseline tier entry before the generic callable
  dispatcher; cache the `VjBaselineChildPlan` by VM owner and closure identity,
  and discard it when code validation fails.
- [x] Pass the C++20 runtime suite (`7944/7944`) and rebuild the actual host
  `vj` artifact before the listener check.
- [x] Run the two-round c16 shape listener diagnostic: Node/Express
  `18,113 req/s`, VJ source `1,793 req/s`, and VJ native/AOT `44,974 req/s`,
  with source readiness `369.7 ms`.
- [ ] Assign product-performance credit only after a same-binary controlled
  pre/post A/B; this run is diagnostic because process state and the Node
  control varied.
- [ ] Continue from cached tier entry to a VM-owned continuous handler region;
  cached activation metadata alone does not remove per-request frame/value
  boundaries.

Formatter is outside this batch and was not run.

### Route metadata fast-path diagnostic — 2026-08-29

- [x] Precompute the narrow terminal `/:param` shape at route registration and
  reuse it during route matching and parameter extraction; preserve the
  general matcher for wildcard, optional, grouped, and otherwise unsupported
  patterns.
- [x] Rebuild the real VJ artifact and pass `zig build test-express-stress`;
  nested-router and Express stress fixtures completed successfully.
- [x] Run the two-round c16 listener diagnostic: VJ source `2,646.7 req/s`,
  Node/Express `18,660.1 req/s`, VJ native/AOT `45,554.6 req/s`; all measured
  requests succeeded.
- [ ] Do not assign general product-performance credit yet: this is a narrow
  route-shape optimization on a small diagnostic workload, not a controlled
  randomized matrix or proof that the VM/source path is generally competitive.

Formatter is outside this batch and was not run.

### Linux x86_64 container listener diagnostic — 2026-08-29

- [x] Build the repository-provided Ubuntu 22.04 container in
  `linux/amd64` mode and verify the container architecture is `x86_64`.
- [x] Run `vjblog/migrate.vj`, launch the ReleaseFast `vjblog/api.vj`, and
  verify `GET /api/posts?page=1` returns HTTP 200 with the seeded post.
- [ ] Treat this as native Linux release evidence. The current host is arm64,
  so the observed x86_64 result is emulated-container diagnostic evidence only.
- [ ] Close the complete `install-vj-release` Linux graph; the auxiliary tool
  targets currently fail to link `arena_*`, native compiler, and bytecode
  symbols. Formatter remains outside this batch and was not run.

### VJ-ENG-B09-T00 — Persist validated runtime artifacts for source startup

- [ ] Define and verify a bytecode/semantic artifact contract that `vj run`
  can load without reparsing the complete import graph. Include invalidation,
  compiler/runtime identity, ABI compatibility, and cold-cache versus warm
  startup evidence.

Measurement checkpoint 2026-08-29: an already-built Arm64 native Express
fixture reached its internal listener-ready trace in approximately `3.2 ms`;
five direct parent-observed spawn-to-first-response samples were `39.0 ms` on
the first launch and `0.4–0.6 ms` thereafter. The previous isolated `562 ms`
sample is not accepted as a stable runtime-init cost. The remaining startup
task is to produce controlled cold/warm/packaged evidence and eliminate any
source-path artifact work, not to add listener micro-optimizations based on
that outlier. Formatter is outside this batch and was not run.

Cold VJBlog attribution checkpoint 2026-08-29: with an isolated empty cache,
the baseline listener reached readiness in `6554.96 ms` and completed `30/30`
requests. The module graph rebuilt 51 entries; reported phase work included
`5108.39 ms` compilation, `9950.90 ms` IR, and `1013.80 ms` bytecode. These
worker phase counters overlap and are not additive wall time, but they identify
source compilation/IR construction—not listener setup—as the cold-start owner.
The next acceptance must prove a reusable packaged entry/code image and its
invalidation and relocation behavior.

Linked-image checkpoint 2026-08-29: `vj build vjblog/api.vj --emit bytecode`
successfully emitted one linked image containing all 83 application and
dependency modules. Direct execution of that image, with an isolated migrated
database and `VJBLOG_PACKAGE_ROOT` pointing at the VJBlog package, reached
`GET /health = 200` and `GET /api/posts?page=1 = 200`. The first direct attempt
also exposed a real relocation contract gap: without `VJBLOG_PACKAGE_ROOT`,
the artifact derives the package directory from the `.vjbc` location and
exits before listening because VJBlog's external config/API assets are not
embedded. This proves linked bytecode loading works, but T00 stays open until
package-root relocation, identity/ABI checks, and invalidation are defined
and verified. Formatter is outside this batch and was not run.

Standalone-host relocation checkpoint 2026-08-30: `vj-server` now accepts
`--package-root <path>` and injects the package root before loading a linked
artifact. `check-vj-server-linked-vjblog` removes `VJBLOG_PACKAGE_ROOT` from
the server environment and passes the root only through this host argument;
the unprovisioned-schema, real listener, data-plane no-write, startup-trace,
and clean-shutdown assertions all pass. This closes the implicit-environment
part of the relocation contract; embedded assets and serialized VM snapshots
remain separate non-goals of the current artifact format.

Artifact namespace checkpoint 2026-08-30: the local artifact resolver now
handles multiple immutable target/configuration namespaces by selecting the
unique newest executable after configuration filtering, while preserving an
explicit `VJ_ARTIFACT_ROOT` override. This restores the generic startup-trace
and portable-module-cache gates without deleting namespaces still referenced
by live compiler-service or application processes. Both gates pass on the
current macOS host.

Incremental-build checkpoint 2026-08-30: `build/runtime.zig` no longer passes
`--no-cache` when generating the native stdlib object and bitcode. Repeated
ReleaseFast builds now reuse all 55 module-cache entries (`reused=55,
rebuilt=0`) and LLVM object compilation reports sub-millisecond native work on
the second run. The compile-input identity is content-based and stable across
Zig's cache executable and the installed executable, while compiler changes
still invalidate the module pack. On the current macOS host, the first
post-invalidation ReleaseFast run took 43.847s and the next run took 3.254s;
`-Dstdlib_lto=true` keeps the optional bitcode lane explicit and passed in
31.686s. The first clean run remains expensive because the compiler frontend
and module graph must be initialized; this closes the accidental cache-disable
and unstable-install-identity defects but does not yet close compiler-daemon
or packaged-artifact startup work.

Artifact-load checkpoint 2026-08-30: `bc_read_file` now uses a POSIX private
`mmap` for linked bytecode and releases the mapping after deserialization,
while retaining the existing buffered fallback for unsupported or failed
mapping paths. ReleaseFast build, `test-bytecode` (`44/44`), native-tier
promotion, and the real `vj-server` linked-VJBlog listener gate all passed.
The server trace observed `artifact.load=19.374ms` in this run; this is a
single diagnostic sample and is not credited as a measured speedup until the
startup benchmark lane reports controlled repeated comparisons.

Initializer-index checkpoint 2026-08-30: linked `.vjbc` artifacts now persist
the function-table index corresponding to each ordered module initializer.
Artifact production resolves the name once; `vj-server` then materializes the
initializer closure directly by index instead of repeating a global-name
lookup during startup. Deserialization validates a one-to-one index table and
keeps the name path for older artifacts. A rebuilt 28-module linked Express
artifact loaded and served a real `/health` request with the expected JSON
body; VM/native parity (`19/19`) and the real baseline-tier check passed.
This removes one startup lookup layer but does not claim a startup-image win:
the initializers still execute and the versioned persistent VM/startup image
remains open. Formatter is outside this batch and was not run.

Entry-index checkpoint 2026-08-30: linked artifacts also persist the selected
`__vj_init`/`main` function-table index. `vj_vm_prepare_entry()` consumes the
validated index and reads the function's exact serialized name length; only
pre-indexed artifacts avoid the legacy name scan. A rebuilt linked artifact
passed a real listener `/health` check after this change. This is startup
metadata elimination, not restoration of initialized VM state: the entry
function still executes on every process start, so the versioned startup-image
task remains open. Formatter is outside this batch and was not run.

Canonical-entry checkpoint 2026-08-30: `vj_vm_prepare_entry()` now reuses the
VM module cache's canonical entry closure instead of allocating a second
`VjFunction`/`VjClosure` pair at execution start. This preserves function
identity for tiering and feedback while removing duplicate startup object
construction. The post-change VM/native parity gate passed `19/19`; this is a
correctness and lifecycle improvement, not a startup-speed claim. The entry
body still executes on each process start until the versioned startup image is
implemented. Formatter is outside this batch and was not run.

Startup attribution checkpoint 2026-08-30: a real linked 28-module Express
listener with startup and baseline traces showed `module.initialize` at
effectively zero work while `top-level.run` consumed approximately `1.46s`
before listener readiness. The baseline trace only promoted the cold
`stdlib/std/string.vj::substring` helper; `__vj_init` itself did not reach a
baseline threshold. This rules out initializer-name lookup and duplicate
entry-closure construction as the dominant startup owner. The remaining
startup work is entry-body execution (module global setup, route registration,
and listener creation), so the next implementation must provide a validated
precomputed/restoreable entry state rather than another lookup cache.
Formatter is outside this batch and was not run.

Native AOT startup attribution checkpoint 2026-08-30: after rebuilding the
VJBlog API as a native executable and supplying the explicit
`VJBLOG_PACKAGE_ROOT`, the real `/health` listener completed its native
startup trace in `37.195ms` (`native.listener.ready`) and returned the expected
JSON body. The earlier multi-second result therefore belongs to the linked VM
development host path, not to the native AOT executable. The failed probe that
omitted `VJBLOG_PACKAGE_ROOT` was rejected by the package-asset readiness check
and is not performance evidence. This closes the configuration-correct native
AOT startup smoke slice, but does not claim Node parity: a controlled
same-application Node/VJBlog measurement, cold process-spawn-to-first-response,
RSS, and startup-image restore are still open. Formatter is outside this batch
and was not run.

### VJ-ENG-B09-T01 — Continuous managed hot regions (Node/V8-derived)

Implementation checkpoint 2026-08-29: the shared runtime feedback record now
exposes an explicit site kind (binary, field load/store, or call), an exact
interpreter deopt bytecode offset, and a miss counter. The existing mid-tier
graph keeps lazy deoptimization for the generic tagged binary path, and the
focused runtime-feedback regression passes `1/1`. This closes only the
feedback-record contract slice; continuous managed-region compilation,
representation lowering, and real-listener performance acceptance remain
open.

Architecture finding 2026-08-29: the current AOT integrated route plan in
`src/runtime/vj_native_net.cpp` is not used by the VM/source listener. The VM
network plugin enters `src/vm/vm_stdlib_net.cpp`, where the native-worker loop
still dispatches each request through `vj_vm_call_value`. Enabling the AOT
environment variables cannot bridge these owners safely: the source path must
first receive a VM-owned typed-frame/handler entry contract with GC roots and
deoptimization state. Native/AOT throughput evidence therefore cannot be
credited to the source/VM path.

Implementation checkpoint 2026-08-29: the VM native-worker loop now attempts
`vj_vm_invoke_native_tier_impl` directly for its stable closure handler before
falling back to `vj_vm_call_value`. This removes repeated generic callable
dispatch once a valid tier is installed without manufacturing an AOT frame or
crossing the VM GC owner. The change passes `7370/7370` C++20 runtime tests;
real-listener A/B evidence and the larger continuous handler-region work remain
open.

Implementation checkpoint 2026-08-29 (steady-state baseline entry): when the
native tier is disabled and a validated baseline child plan is resident, the
VM worker now enters baseline directly instead of re-running native-tier
promotion checks on every request. The new entry passes the Express stress
suite and C++20 runtime tests (`7270/7270`). A same-shape two-round c16
diagnostic measured VJ source at `2,653.1 req/s` versus the preceding
`2,646.7 req/s`; the change is within this small run's noise and receives no
performance credit. Native/AOT measured `46,017.2 req/s`, which remains a
separate owner path. Continuous managed handler-region execution remains open.

The child-plan switch was also exercised sequentially at c16/300 requests:
plan-off measured source `2,356.9 req/s`, and plan-on measured `2,369.0
req/s`. These are one-round diagnostics with different Node controls and no
performance credit; they reinforce that activation-plan lookup is not the
dominant gap. The parallel attempt that exited before readiness was discarded
as a port collision, not recorded as a runtime failure.

Implementation checkpoint 2026-08-29 (integer predicate inlining): the
baseline compiler now recognizes a narrow integer-only comparison leaf
(`CMP_LT/LE/GT/GE`) and emits the tagged-int guards plus boolean result in the
caller on both x86_64 and arm64. Non-integer inputs take the existing exact
deoptimization path. Express stress and C++20 runtime tests pass; the same
two-round c16 listener diagnostic measured source `2,633.7 req/s` versus the
prior `2,653.1 req/s`, so no performance credit is assigned. The lack of a
gain further narrows the remaining cost to broader nested regions and object/
array operations rather than these small predicate leaves.

Implementation checkpoint 2026-08-30 (direct function native entry): known
mid-tier function calls now try `vj_vm_invoke_native_tier_function_impl`
before materializing the canonical module closure. The direct entry preserves
the existing promotion admission, six-argument ABI guard, and `NotHandled`
fallback, so baseline/interpreter execution remains the owner for pending,
variadic, captured, wide, or managed-ABI calls. ReleaseFast compilation and
the real `check-vj-native-tier-promotion` gate pass. This is a call-boundary
correction; no throughput credit is assigned until a trace-free repeated
source-listener benchmark proves a gain.

Architecture checkpoint 2026-08-30 (VJBlog path attribution): the controlled
shape workload now demonstrates that the native route-plan path is not
intrinsically behind Node: at c8/100, one macOS Debug round measured VJ native
`23,181 req/s`, Node Express `7,436 req/s`, VJ raw-frame native `26,666
req/s`, and Node raw-frame `17,461 req/s`. This is benchmark evidence for the
small synthetic workload only. A freshly rebuilt VJBlog API, exercised on a
real isolated listener with `VJ_NATIVE_ROUTE_PLAN_DEBUG=1`, reported
`disabled: logging/cors` during plan construction and then `route_plan_hits=0`;
the observed `/health` request took about `5.65 ms`, while `/api/auth/login`
took about `986 ms` because it includes SQLite and JWT work. The controlling
finding is that VJBlog's ordinary business path still falls through the
generic Request/Response dispatcher rather than entering the optimized route
plan. Do not claim global VJ-over-Node performance from the synthetic result.
The next root task is a semantics-preserving middleware-aware optimized region:
logging, CORS/security headers, transport guards, and error handling must be
represented in the same compiled request plan, or the plan must explicitly
retain their owner-thread execution instead of disabling the whole route
path. Formatter is outside this batch and was not run.

Implementation checkpoint 2026-08-30 (canonical HTTP header lookup): the VJ
Express `headerValue` helper now checks the ingress-canonical lowercase key
before normalizing or scanning manually constructed objects. The native
pending-request lookup also compares header names case-insensitively without
allocating a temporary lowercase string. Express stress passed after the
change; no throughput credit is assigned until a trace-free VJBlog listener
benchmark confirms a reduction in request-path cost. Formatter is outside
this batch and was not run.

Measurement checkpoint 2026-08-30: after rebuilding the affected VJBlog API,
the real source listener returned all `30/30` requests with HTTP `200` at c4.
The two observed rounds measured `291.1` and `290.3 req/s`, with warm-cache
p50 latency `12.05 ms`. This is a current correctness/stability observation,
not a paired before/after result; the header lookup change receives no
performance credit. The dominant open item remains the unoptimized VJBlog
middleware and managed handler boundary.

- [ ] Define one feedback-vector record per ordinary call and field site:
  receiver shape identity, target identity, operand/result representation,
  miss state, and exact bytecode deopt PC.
- [ ] Make the baseline/mid-tier compiler consume the same record without
  reconstructing a generic VM call for every stable child activation.
- [ ] Compile one continuous same-owner Express handler region containing a
  stable route call, Request/Response field access, and JSON response build.
- [ ] Attach an interpreter-compatible frame-state map to every guard and
  prove one deoptimization resumes at the original bytecode operation without
  duplicated side effects.
- [ ] Add a real listener gate that reports tier residency, interpreter
  re-entry count, child activations, boxed values, allocations, and p50/p95/p99
  latency separately from transport time.
- [ ] Require trace-free randomized c1/c16/c64 Node/VJ rounds before assigning
  product-performance credit. Rejection counts and compiled-function counts
  remain diagnostics only.

### VJ-ENG-B09-T02 — Managed representation and escape boundary

Implementation checkpoint 2026-08-29: native metadata and invocation now have
an explicit category for tagged `VjValue.bits` (`7`) instead of treating
`any` as an ambiguous scalar default. The admitted surface is intentionally
limited to copy/return leaves until GC roots, safepoints, and runtime-call
ownership are carried through the managed entry. The end-to-end identity
regression proves VM-to-LLVM promotion and exact null/bool/int/double bit
round-trips (`zig build test-cpp20-runtime`: `4517/4517`). The admission bug
where an `IR_RET` with `any` was rejected as a managed instruction is fixed.
The managed field-read slice now declares direct `IR_STRUCT_GET` runtime edges
on demand and maps resolver-found externals; its observable ABI fixture passes
in the same target (`zig build test-cpp20-runtime`: `6454/6454`). This does
not yet prove production dynamic-object lifetime/GC ownership. The follow-up
managed field-write slice now applies the same demand-driven declaration to
`IR_STRUCT_SET` and verifies object/index/value tagged bits reach the resolved
runtime symbol; the focused lane passes `7696/7696`. These are ABI and symbol
binding proofs, not production dynamic-object lifetime/GC or Express throughput
proofs. No Express throughput credit is assigned.

The next managed-call slice admits only a same-module, synchronous, non-
variadic, non-capturing leaf `IR_CALL`; runtime, interface, dynamic, recursive,
and nested-call targets remain on the interpreter path. A focused regression
now proves a caller can execute a local `any` helper through the native entry
and preserve exact tagged bits (`zig build test-cpp20-runtime`:
`7568/7568`). This is direct-call ABI evidence, not yet a general managed-call
or Express-handler promotion guarantee.

The promoted-entry boundary now accepts optional argument-scope callbacks from
the configured runtime resolver. It retains the original `VjValue.bits` array
before entering native code and releases that exact scope after return; the
hooks are propagated through CLI and linked-application runner paths. A
focused regression proves balanced scope entry/exit around a managed field
write (`zig build test-cpp20-runtime`: `7977/7977`). The test uses observable
hooks, so allocation-triggered production GC and listener evidence remain open.

The mid-tier direct-call path also now preserves the three-state call result:
a baseline-child terminal error returns `2` instead of the legacy boolean
`false` (`0`, which means recoverable deopt). The C++20 runtime regression
passes `7526/7526`; this is correctness and telemetry hygiene, not throughput
credit. The continuous managed handler region remains open.

- [ ] Give the hot Request/Response frame a stable shape ID, typed field
  offsets, and mutation/version invalidation.
- [ ] Keep primitive status, length, route parameters, and string slices in
  typed slots through the optimized region; box only at an explicit generic or
  escaping boundary.
- [ ] Add request-local allocation accounting and promote only values returned,
  stored, or captured by asynchronous work.
- [ ] Prove JSON, error, abort, keep-alive, and GC-root parity on the owner
  thread; the fast path must fail through the same semantics-preserving guard.

### VJ-ENG-B09-T03 — Tier controller and owner-loop budget

- [ ] Replace function-count-only promotion decisions with a bounded
  interrupt-budget policy that accounts for hot calls, backedges, compile cost,
  and owner-loop lag.
- [ ] Allow asynchronous compilation/install only at an explicit owner-loop
  checkpoint; never block the I/O owner on code generation.
- [ ] Measure warm-up, compile/install cost, tier residency, deopt rate, and
  event-loop lag against the Node control.
- [ ] Keep formatter execution outside all runtime and HTTP batches.

### VJ-ENG-B09-T04 — Data-flow native predicate wrapper

- [x] Add a name-independent matcher for compiler-generated temporary-local
  wrapper bodies that call one stable native target and apply an integer
  predicate.
- [x] Guard the native identity through the existing monomorphic callsite and
  retain the generic child activation on a miss or type failure.
- [x] Add VM coverage for negative, zero, and positive predicate results,
  native side-effect count, and child-activation reduction; focused acceptance
  passes `1/1`.
- [x] Prove the real ReleaseFast listener path: 300 c16 `/health` requests
  return `300/300` HTTP 200 responses and `hasText` child activations fall from
  `3806` to `6`. This is one wrapper-boundary result, not closure of B09 or the
  complete Node competitiveness gate.

Formatter is outside this batch and was not run.

### VJ-ENG-B08-T17 — Managed-array machine region and profitability gate

- [x] Add RED regressions proving baseline `A_GET` crossed a shared builtin and
  `A_SET` rejected tier compilation.
- [x] Emit guarded arm64 and x86_64 array read/write paths with integer and
  negative-index normalization, bounds checks, and exact pre-mutation deopt.
- [x] Preserve non-array, string-index, and invalid-index interpreter semantics
  rather than widening the fast path contract.
- [x] Prove successful `A_SET` followed by `A_GET` executes with zero shared
  builtins and zero deoptimizations.
- [x] Pass macOS arm64 Debug and ReleaseFast VM acceptance (`136/136`) and the
  full Debug build plus baseline source gate.
- [x] Run the trace-free default-product VJBlog A/B with closure tiering off:
  median throughput `1.0417x`, warm-only median `1.0712x`, seven of nine pairs
  improved, median p50 ratio `0.9166`, and median p95 ratio `0.9493`.
- [x] Prove mechanism closure under the experimental closure tier: array fast
  paths remove both observed `A_SET` rejections; only unrelated `F_SUB`
  rejection remains.
- [x] Reject closure-tier product credit after its combined nine-pair result
  remains a regression at `0.9447x` median throughput (`0.9601x` warm-only).
- [x] Reproduce the x86_64 emitter in an exact W^X executable, fix independent
  tag-mask/payload-mask faults, and execute the guarded negative-index load.
- [ ] Pass the final `136/136` suite in a native Linux x86_64 environment. The
  Rosetta-hosted Docker build stopped making progress inside Zig `build-lib`;
  that infrastructure failure is not acceptance evidence.
- [ ] Add a tier-profitability controller based on measured execution benefit,
  code size, deoptimization, and helper-transition cost; hotness alone must not
  enable a product-regressing tier.
- [ ] Build the SSA optimizing tier that consumes runtime feedback for unboxed
  managed values, stable-call inlining, escape analysis, and explicit frame
  state. Isolated opcode coverage is not the completion criterion.
- [ ] Run Linux real-listener acceptance and the unrestricted randomized
  Node/VJ matrix before changing the cross-runtime score.

Formatter is outside this batch and was not run.

### VJ-ENG-B08-T16 — Plateau attribution and non-substitutable metrics

- [x] Reclassify the observed gap as two independent roots: repeated
  launcher/build work and discontinuous boxed source-handler execution.
- [x] Require separate launcher/build, source-listener, packaged-listener, and
  warmed request-execution measurements; no lane may claim closure for another.
- [x] Reproduce the warm ReleaseFast build lane with all 55 module artifacts
  reused while aggregate semantics still cost `323.25 ms`, cache loading cost
  `74.78 ms`, planning cost `98.26 ms`, and native stdlib outputs were rebuilt.
- [x] Make the ordinary development serve path consume unchanged compiler and
  native artifacts without invoking their build producers.
- [ ] Build the feedback-driven SSA/CFG optimizing tier required to keep
  unboxed values and inlined stable calls across an entire handler region.
- [ ] Re-run all four lanes with randomized same-machine rounds before assigning
  startup or throughput credit.

Formatter is outside this batch and was not run.

### VJ-ENG-B08-T15 — Lazy runtime feedback vector and mid-tier input

- [x] Audit the historical PGO owner and prove it is not connected to VM
  execution or baseline compilation.
- [x] Keep runtime feedback in the VM layer instead of introducing a
  VM-to-codegen dependency or preserving the colliding profiler type name.
- [x] Allocate the VM-owned feedback manager lazily at the eighth function
  invocation; calls one through seven retain zero feedback allocation.
- [x] Record independent lhs, rhs, and result representation histograms for
  completed binary bytecode operations during interpreter warmup.
- [x] Retain a stable per-function feedback identity until VM destruction.
- [x] Prove real bytecode collection before tier-up: 24 monomorphic integer
  observations exist after invocation 31, and invocation 32 installs baseline
  code.
- [x] Pass macOS arm64 and Linux x86_64 VM acceptance (`118/118`).
- [x] Build the first feedback-consuming single-basic-block SSA graph without
  source-pattern matching or a baseline-tier dependency.
- [x] Keep a tagged parameter, unboxed `int64` constant/add region, and box
  only at the tagged return boundary when all three operation roles are
  monomorphic integers.
- [x] Attach the exact pre-operation interpreter locals and operand stack to
  both the integer type guard and overflow-capable add.
- [x] Prove missing feedback emits `TaggedAdd` and no speculative integer
  nodes; unsupported bytecode rejects graph construction explicitly.
- [x] Pass the combined graph/feedback VM acceptance on macOS arm64 and Linux
  x86_64 (`118/118`).
- [x] Split graph construction into validated instruction/CFG discovery and
  predecessor-state-driven SSA construction.
- [x] Publish per-block bytecode bounds, ordered predecessors/successors, and
  node ownership; preserve the condition frame before branch stack mutation.
- [x] Build an `int64` stack phi at a real four-block diamond merge and retain
  predecessor input order.
- [x] Reject unequal merge stack heights as invalid bytecode.
- [x] Reject backward/self edges until loop-header phis and fixed-point state
  propagation exist; never process entry while silently ignoring a backedge.
- [x] Pass the combined acyclic-CFG acceptance in macOS Debug, macOS
  ReleaseFast, and Linux x86_64 (`121/121`).
- [x] Add loop-header provisional phis, append backedge values in predecessor
  order, and reject representation or frame-shape mismatches.
- [x] Compute per-block local use/def and backward fixed-point `liveIn/liveOut`;
  create loop phis only for live-in locals and prove a dead parameter receives
  no phi.
- [x] Pass the loop-phi/liveness acceptance in macOS Debug, macOS ReleaseFast,
  and Linux x86_64 (`122/122`).
- [x] Split every critical edge with a synthetic single-predecessor,
  single-successor block and one owned `Jump`; record backedges explicitly so
  inserted block IDs cannot corrupt loop-header scheduling.
- [x] Pass the critical-edge acceptance in macOS Debug, macOS ReleaseFast, and
  Linux x86_64 (`123/123`).
- [x] Replace block-order loop inference with dominator plus DFS-retreating-edge
  analysis; publish natural-loop nesting depth, accept reducible nested loops,
  and fail closed on irreducible two-entry cycles without rejecting acyclic
  backward-layout edges.
- [x] Pass the loop-policy acceptance in macOS Debug, macOS ReleaseFast, and
  Linux x86_64 (`126/126`).
- [x] Add receiver shape/version feedback for field loads and stores. The
  VM-owned hidden-class registry now supplies shared immutable `Shape*`
  identities to primary typed `VjObject` instances. Interpreter warmup records
  receiver and post-store shapes at exact `O_GET/O_SET` bytecode offsets;
  mid-tier emits eager `CheckObjectShape` plus fixed-index `LoadField` and
  `StoreField` nodes only for a stable monomorphic layout. A second layout
  makes the site polymorphic and rejects specialization, while field expansion
  invalidates the object's fast shape instead of leaving a stale guard valid.
- [x] Pass the object-shape feedback/graph acceptance in macOS Debug, macOS
  ReleaseFast, and Linux x86_64 (`128/128`).
- [x] Move call-target observation into the shared warmup vector so the
  optimizing tier does not depend on baseline-only metadata. Dynamic
  `BC_CALL` now records exact closure/function/native identity, owning
  function metadata, argument count, and mono/poly/mega state in the shared
  operation vector during interpreter warmup. Baseline execution continues
  updating that same vector, so a post-tier target change cannot remain hidden
  in baseline-private call-site state. The VM GC visits retained feedback
  targets so exact closure identities and captured environments cannot become
  stale pointers. Mid-tier consumes stable monomorphic feedback as an eager
  exact-target guard plus a lazy known-target call with precise result
  placement; cold or polymorphic sites emit a generic lazy call instead of
  retaining stale specialization. macOS Debug and ReleaseFast pass `129/129`;
  Linux x86_64 and general executable lowering remain open.
- [x] Pass the shared dynamic-call feedback acceptance in macOS Debug and
  ReleaseFast (`129/129`).
- [ ] Pass the shared dynamic-call feedback acceptance in Linux x86_64
  (`129/129`) using a functioning cached/native Linux runner. The isolated
  amd64 Docker cold build stopped accumulating CPU time and was terminated
  rather than reported as a pass.
- [x] Complete the currently supported non-inlined SSA/CFG frame contract:
  classify eager checks/overflow and lazy generic operations, retain exact
  pre-operation locals/stack, resume bytecode and result placement, validate
  every deopt frame, and materialize interpreter-initialized null locals.
- [x] Pass the eager/lazy frame-state acceptance in macOS Debug, macOS
  ReleaseFast, and Linux x86_64 (`127/127`).
- [ ] Select tagged, int64, float64, boolean, and object representations and
  keep unboxed values across hot regions.
- [x] Consume monomorphic shared call-target feedback in the executable tier
  for capture-free, same-module integer leaf function and closure values. The
  installed machine code checks the exact tagged callable identity before
  reading arguments, keeps target,
  integer-tag, and overflow guards ahead of every stack mutation, writes the
  result directly into the dynamic call's callee slot, and resumes the original
  `BC_CALL` exactly once on guard failure. Focused coverage proves no child
  activation on the inline path and one deoptimization when the target changes;
  macOS Debug and ReleaseFast pass `130/130`. A 15-pair ReleaseFast source
  microbenchmark measures `216.233 ms` generic dynamic dispatch versus
  `105.378 ms` feedback inlining, with a `1.778x` paired-speedup median. Tier
  tracing confirms `applyIncrement` changes from 316-byte generic code plus a
  separately compiled/executed `increment` child to 464-byte inline code with
  no child compilation or execution. This narrow result does not close general
  stable-call inlining or assign VJBlog/product-performance credit.
- [ ] Add exact eager/lazy deoptimization, stable-call inlining, and escape
  analysis/scalar replacement.
- [ ] Run repeated same-binary source-listener A/B against Node before assigning
  any product-performance credit.
  A deterministic seven-pair real VJBlog source-listener diagnostic on
  2026-08-28 alternated `VJ_VM_BASELINE_INLINE=0/1` order and stayed below the
  product's 100-request-per-IP rate limit with 80 requests per fresh process.
  The median paired throughput ratio was `1.0019x`; individual pairs ranged
  from `0.7767x` to `1.2402x`, so the narrow integer-leaf inline has no
  repeatable VJBlog throughput credit. Excluding the first cold-filesystem
  process, readiness was about `104-212 ms` in both lanes. A representative
  warm trace compiled 194 functions in only `3.521 ms` but emitted 455,508
  bytes of baseline code; `dispatchRequestCore` (39,496 bytes) and
  `matchRouteInfo` (22,796 bytes) were the largest regions. Both lanes reported
  the same 166 executions, 28 OSR executions, and five rejections. This moves
  priority from additional narrow leaf cases to continuous managed-value
  handler regions, indexed route dispatch, and separately attributed cold
  startup. The Node control and Linux listener acceptance remain open.
- [x] Preserve ordinary function-value calls inside continuous baseline regions.
  A `FUNCTION` value now resolves to the module loader's GC-rooted canonical
  closure instead of allocating a closure and deoptimizing the caller. Both
  baseline-child and interpreter-child entry validate closure/function identity.
  The focused non-leaf regression proves caller execution, child execution,
  reusable activation-plan hits, and zero caller deoptimizations. Debug and
  ReleaseFast VM acceptance pass `132/132` with the combined slice.
- [x] Add cumulative power-of-two tier samples with per-function deopt,
  interpreter-bridge, child-execution, call hit/miss, activation-plan,
  inlined-site, mono/poly-site, and forwarded-native counters. The source
  baseline gate requires these machine-readable fields. A real VJBlog trace
  showed no sustained deopt concentration; the dominant cost was fragmented
  baseline child activation, led by `string.len`, `string.substring`,
  `json.nodeType`, and `array.getAt`.
- [x] Fold guarded native forwarding wrappers without function-name special
  cases. Baseline compilation symbolically proves an exact parameter-preserving
  `LOAD_GLOBAL` + native call + return shape through compiler-generated local
  copies. Runtime dispatch checks the current global cell against the learned
  native identity before bypassing the wrapper; binding changes fall back to
  canonical execution and preserve the original error. Focused coverage proves
  no stale native call after mutation.
- [x] Run a trace-free, deterministic nine-pair real VJBlog listener A/B under
  the product's default 100-request-per-IP limit (`80` requests per fresh
  process, concurrency `8`). Guarded native forwarding improved eight of nine
  throughput pairs; median throughput ratio was `1.1442x`, median p50 ratio
  `0.9822`, and median p95 ratio `0.8197`. Separate mechanism tracing recorded
  `60,509` forwarded native calls and reduced sampled aggregate child
  executions from `96,615` to `28,309` (about `70.7%`). This is focused VJBlog
  workload credit, not a Node comparison, unrestricted-throughput result, or
  Linux acceptance.
- [x] Add per-callsite cumulative tier diagnostics. Power-of-two samples now
  identify the function-relative bytecode offset, argument count, exact learned
  target, target kind, hit/miss and activation-plan counts, forwarding count,
  direct/dynamic shape, inline state, and mono/poly state. A source gate proves
  the emitted `callIncrement -> increment` identity rather than relying on
  function-level aggregate counters.
- [x] Remove the native parameterized ABI's six-argument limit from baseline
  tier selection. Calls wider than six arguments now skip only the current
  native-entry ABI and continue through baseline hotness, compilation, and
  child execution. A focused seven-argument caller/callee regression passes;
  combined macOS Debug and ReleaseFast VM acceptance is `133/133`.
- [x] Prove the wide-call mechanism on the real VJBlog listener. With the fix
  disabled, `dispatchRequestCore -> dispatchMatchedRouteCore` remained at
  `64` misses, `0` hits, and the target emitted no tier event. With the fix
  enabled, the target compiled and reached `32` sampled executions with no
  deopt; the parent site recorded `17` misses, `47` hits, and `47` activation
  plan hits. The compiled target contained 36 callsites, so this closes a tier
  selection defect rather than the general managed-value region.
- [x] Reject product-performance credit for this slice. A trace-free,
  deterministic nine-pair A/B reported a `0.9899x` median throughput ratio,
  `0.9999x` after excluding the first cold-filesystem pair, with only four of
  nine pairs improving. Median p50 and p95 ratios were `1.0800` and `0.9432`.
  The next measured blocker is `BC_CLOSURE_NEW`: `runMiddlewareChain` and
  `runRouteMiddlewareChain` remain baseline-rejected.
- [x] Implement root-correct closure instantiation across interpreter and
  baseline execution. `BC_CLOSURE_NEW` now decodes its variable capture-flag
  payload, reuses the module cache's canonical `VjFunction` metadata, allocates
  only the per-instance closure/upvalue environment, supports closed/open/
  inherited captures, closes captures before a lightweight baseline frame is
  reclaimed, and relocates open-upvalue pointers when the value stack grows.
  Focused closed/open capture regressions pass in the combined macOS Debug and
  ReleaseFast VM suite (`135/135`).
- [x] Prove the closure mechanism on a real VJBlog listener without assigning
  product credit. With the experimental gate enabled, `runMiddlewareChain`
  and `runRouteMiddlewareChain` compile and reach `64` and `32` sampled
  executions with zero deoptimizations. The captured Express lambda also
  compiles and reaches `32` sampled executions with zero deoptimizations; the
  closure-related rejection count falls to zero.
- [x] Reject the closure tier as a default product optimization. A trace-free,
  deterministic nine-pair A/B measured only `0.9331x` median throughput
  (`3/9` pairs improved), with median p50 and p95 ratios of `1.0636` and
  `1.0994`. Five-pair orthogonal diagnostics were noisy and non-additive:
  closure-body-only measured `1.0085x`, while closure-creator-only measured
  `1.0880x`. The combined regression is the controlling result. Closure
  baseline compilation therefore remains explicit through
  `VJ_VM_BASELINE_CLOSURES=1`; canonical metadata reuse and lifetime fixes stay
  enabled in the interpreter. The next root task is a tier-profitability gate
  plus direct machine-code call/managed-value fast paths, not broader hotness-
  only promotion.
- [x] Re-run the combined VM slice in the maintained Linux x86_64 ReleaseFast
  container. The read-only repository mount and disposable Zig/libsodium
  caches passed `135/135`, matching macOS Debug and ReleaseFast.
- [x] Re-run the forwarding-wrapper VM acceptance on Linux x86_64. The
  maintained release container passed the final combined ReleaseFast VM slice
  `132/132`. The repository was mounted read-only; CAF cache, the writable
  libsodium source copy, Zig caches, and artifacts lived only inside the
  disposable container.
- [ ] Re-run the forwarding-wrapper listener acceptance on Linux x86_64, then
  run the randomized Node control matrix without the VJBlog rate-limit ceiling
  before changing the cross-runtime score. VM correctness does not substitute
  for real listener startup and request-path evidence.

Formatter is outside this batch and was not run.

### VJ-ENG-B08-T14 — Guarded direct inlining and baseline OSR

- [x] Add an exact guarded same-module integer leaf inlining slice for direct
  calls, with argument-preserving deoptimization at the original call PC.
- [x] Prove the successful inline path publishes no child activation and the
  guard-failure path resumes without duplicated argument mutation.
- [x] Record focused credit only: hot-caller baseline runtime falls from
  `456.226` to `429.723 ms` (`5.81%` lower), while the listener A/B remains
  noise-level and receives no product throughput credit.
- [x] Reproduce why the original long-loop workload did not improve: its
  caller is invoked once and the VM had no backedge hotness or OSR path.
- [x] Count taken unconditional and conditional backedges and compile the
  currently executing function after 32 hot backedges.
- [x] Emit loop-header-specific x86_64 and arm64 baseline entry stubs that
  consume the live interpreter locals and operand stack.
- [x] Route OSR success through the ordinary frame-return semantics and route
  guard failure to the exact bytecode PC and operand-stack depth.
- [x] Add a 1,024-backedge deopt retry budget so a mismatched loop does not
  repeatedly bounce between baseline and interpreter tiers.
- [x] Pass first-invocation, exact-deopt, backoff, and conditional-backedge
  regressions inside macOS arm64 VM acceptance (`117/117`).
- [x] Re-run the previously unresponsive source workload: interpreter median
  `2249.973 ms`, OSR baseline median `47.052 ms`, paired median speedup
  `40.78x` over five alternating runs.
- [x] Pass Linux x86_64 VM acceptance for the final combined slice
  (`117/117` in the maintained release container).
- [x] Re-run macOS ReleaseFast c16/3000 listener acceptance: Node Express
  `33,608.7 req/s`, VJ source `17,339.0`, VJ native `43,980.4`, Node raw
  `42,422.5`, and VJ raw `56,866.1 req/s`; source readiness remains
  `168.8 ms` versus Node's `84.1 ms`.
- [ ] Re-run Linux x86_64 real-listener acceptance; VM execution acceptance
  does not substitute for listener startup and request-path evidence.
- [ ] Add managed-value type feedback, unboxing, escape analysis, and explicit
  optimizing-tier frame state; baseline OSR is not the top optimizing tier.

Formatter is outside this batch and was not run.
# VJ-ENG-B02 measurement contract correction — 2026-08-30

- [x] Make `VJ_VM_STATS_FILE` available for both source execution and the
  linked-artifact runner through the shared application cleanup path.
- [x] Run three controlled macOS arm64 iterations with formatter excluded.
- [x] Record Node, VJ VM, VJ native-tier, and packaged-artifact samples plus
  startup phase traces.
- [ ] Replace the bytecode-container startup image with a relocatable,
  versioned prepared runtime/application state that removes repeated top-level
  initialization while preserving external-resource boundaries.
- [ ] Expand the native managed-call ABI so the real VJBlog Express graph can
  use the native tier instead of falling back to the generic VM path.

Observed result with packaged baseline tier enabled: Node process elapsed time
was roughly `22–26 ms` cold and `22–23 ms` hot; packaged VJ bytecode was about
`72 ms` cold and `178 ms` hot, while source/VM and native-tier runs were roughly
`624–632 ms` cold and `1198–1211 ms` hot. The disabled-baseline control was
`645–661 ms` hot, confirming that tier-up is a real but incomplete gain. The
benchmark now has usable diagnostics; the remaining work is runtime/compiler
architecture, not another formatter or microbenchmark change.

### VJ-ENG-B04 baseline constant-return inline checkpoint — 2026-08-30

- [x] Add a guarded baseline inline form for a direct zero-argument function
  whose body returns an immutable integer constant.
- [x] Preserve the existing call-frame replacement and deoptimization layout;
  the inline form has no managed allocation or external call edge.
- [x] Update the baseline gate to accept either safe inlining or an independently
  compiled/executed callee, so the gate checks the tier contract rather than an
  obsolete implementation detail.
- [x] Pass `check_vj_baseline_tier.py` and `zig build` after the change.
- [x] Measure the packaged hot fixture: `178 ms` to `176 ms` in a one-run A/B;
  this is a real but small gain and receives no broad Node-parity credit.

The trace still shows the remaining owner is the caller's loop/OSR and tagged
runtime boundary. The next optimizing-tier task must reduce that boundary
generically; adding more callee-specific constant patterns is not sufficient.
Formatter remains outside this batch and was not run.

### VJ-ENG-B11-T04 — Native callback handoff race — 2026-08-30

- [x] Reproduce the first-request stall: libhv accepted a request between
  `listen()` and native callback registration, queued it for the legacy poll
  path, and the integrated native loop never drained that queue. The benchmark
  then waited for the request timeout before retrying.
- [x] Fix the owning backend boundary in `vj_backend_server_set_request_callback`:
  callback registration now takes ownership of all requests already queued and
  replays them through the registered callback after releasing the server lock.
- [x] Pass `zig build test-vm --summary failures` (`167/167`). The repeated
  ReleaseFast middleware listener no longer stalls for the prior `~10.95s`:
  the fixed run reached application readiness in `~355ms`, with the runtime
  listener trace at `~3.0ms`, and completed all requests successfully.
- [x] Keep formatter outside this batch; it was not run.

This closes a real libhv/VJ native lifecycle defect. The remaining first-process
cost is a separate image/page warm-up and prepared-runtime-state problem; it is
not credited to request dispatch or handler throughput.

### VJ-ENG-B09 tier-controller publication-boundary fix — 2026-08-30

- [x] Rebuild the actual ReleaseFast benchmark artifact after the mid-tier
  compiler change; do not use the older cached launcher.
- [x] Reject exact-boundary and over-budget mid-tier machine-code buffers at
  the final executable-code publication boundary with
  `machine_code_budget_exceeded`.
- [x] Pass the focused VM suite (`161/161`) and verify a real ReleaseFast
  middleware listener (`30/30` HTTP 200, graceful shutdown).
- [x] Confirm `createRequest` and `matchRouteInfo` are rejected rather than
  installed at `262144` bytes in the tier trace.
- [ ] Implement feedback-stable admission and move optimizing compilation off
  the event-loop owner thread before enabling this tier by default.

The measured c1 sample was about `8,890 req/s` for VJ native middleware and
`2,618 req/s` for Node Express. It is a diagnostic single-round sample and
does not assign parity or general performance credit. Formatter remains
outside this batch and was not run.

### VJ-ENG-B09-T06 module identity stale-result guard — 2026-08-30

- [x] Bind each async promotion to its originating module identity.
- [x] Capture the module's process-local runtime identity so allocator address
  reuse cannot make a replaced module look like the original module.
- [x] Reject completed results when either execution generation or module
  identity no longer matches at owner-side publication.
- [x] Pass VM tests (`163/163`) and the native pipeline (`275/275`) after the
  identity, guard, and queued-cancellation changes.
- [x] Add a VM lifecycle regression proving independently created bytecode
  modules receive distinct nonzero runtime identities (`1/1`).
- [x] Pass the focused execution-generation regression (`1/1`) and the native
  pipeline (`275/275`) after the persistent worker-pool change.
- [x] Add a deterministic forced-completion test covering reset and module
  replacement while a worker is active; `vm_mid_tier_rejects_completed_promotion_after_reset_and_module_replacement`
  passed `1/1` and verified that owner-side pumping never publishes the stale
  original-module code.

Formatter remains outside this batch and was not run.

### VJ-ENG-B09 static direct-call arithmetic leaf inline checkpoint — 2026-08-30

- [x] Lower a statically indexed `BC_CALL_W` whose one-argument callee is a
  verified integer arithmetic leaf directly into the caller's SSA graph for
  `add`, `sub`, and `mul`.
- [x] Lower the corresponding one-argument integer negation leaf and preserve
  the existing representation guard plus eager interpreter frame state.
- [x] Keep dynamic `BC_CALL` on its original callable/argument-count path;
  it must never be interpreted as a static function index.
- [x] Verify direct arithmetic and negation execution, dynamic-call behavior,
  reset/module-replacement stale-result rejection, and the complete VM suite;
  current VM evidence is `166/166 PASS`.
- [ ] Generalize this from a verified leaf matcher into callee-graph cloning
  with bounded inlining cost, call-site feedback, polymorphic target guards,
  and exact lazy deoptimization before assigning broad source-tier credit.

This is a compiler-owned SSA inlining slice derived from the V8 speculative
inlining model. It is not yet the continuous managed Request/Response region,
and formatter remains outside this batch and was not run.

### VJ-ENG-B09 direct-call field-load inline checkpoint — 2026-08-30

- [x] Add a generic compiler-owned direct-call leaf transformation for a
  one-argument `LOAD_LOCAL_0; O_GET; RETURN` callee. The caller now reuses its
  receiver and emits the existing `GENERIC_LOAD_FIELD` operation, removing the
  child activation without changing object lookup or ownership semantics.
- [x] Verify the graph contains the field load and no direct-call node, then
  execute the real typed-object call 32 times with zero mid-tier deoptimizes:
  `VJ_VM_TEST_FILTER=vm_mid_tier_inlines_direct_field_load_leaf zig build
  test-vm --summary failures` passed `1/1`.
- [ ] Extend this into feedback-driven shape guards and typed-slot propagation
  inside one continuous Request/Response region. The current slice is generic
  field access and receives no throughput credit until a trace-free paired
  listener measurement demonstrates a change.

Formatter is outside this batch and was not run.

### VJ-ENG-B09 direct-call feedback-vector recording checkpoint — 2026-08-30

- [x] Record `BC_CALL_W` target identity, argument count, and exact call-site
  bytecode offset in the same runtime feedback vector used by dynamic calls.
  Both interpreter dispatch loops now record the resolved direct closure before
  entering the callee, so later specialization has actual call-site evidence.
- [x] Extend the direct-call regression to require a monomorphic call target
  record pointing at the expected function; focused VM verification passed
  `1/1`.
- [ ] Consume this record in the managed-region compiler to connect callee
  field/representation feedback to the caller's direct call. Recording alone
  is not an optimization credit and does not yet establish shape guards or
  continuous Request/Response execution.

Formatter is outside this batch and was not run.

### VJ-ENG-B09 current product-path measurement checkpoint — 2026-08-30

- [x] Re-run the same middleware control without formatter: one macOS
  ReleaseFast round measured Node Express at `3475 req/s`, VJ source at
  `6849 req/s`, and VJ native at `13533 req/s`. This is synthetic middleware
  evidence only and receives no general product credit.
- [x] Re-run the real VJBlog API against an isolated migrated database: the
  source lane completed `30/30` HTTP 200 requests at `2162 req/s`, with
  `3755 ms` cold readiness. The diagnostic phases reported `2959 ms` compile
  and `6507 ms` IR counters (parallel phase counters overlap and are not
  summed into wall time).
- [x] Attribute the remaining product gap to the real VJBlog source startup
  and managed application call graph, not to the synthetic transport lane.
- [ ] Add a paired, trace-free VJBlog source benchmark after the continuous
  Request/Response region is installed; until then no field-inline or
  synthetic middleware result is a product-wide Node parity claim.

Formatter is outside this batch and was not run.

### VJ-ENG-B09 callee field-feedback propagation checkpoint — 2026-08-30

- [x] Consume a monomorphic `BC_CALL_W` target record during direct field-load
  inlining and follow the resolved callee's field-load feedback.
- [x] Emit `CHECK_OBJECT_SHAPE` plus `LOAD_FIELD` in the caller when the callee
  receiver is shape-stable; retain `GENERIC_LOAD_FIELD` when that evidence is
  absent or unstable.
- [x] Verify the typed-object getter executes 32 times, the generated graph
  carries the observed shape ID and field index, and no mid-tier deoptimization
  occurs; full VM evidence remains `167/167 PASS`.
- [x] Carry a stable integer field result into an `INT64` value after the
  caller-side load, guarded by the existing eager deoptimization frame. The
  focused graph regression verifies the representation transition.
- [x] Verify shape invalidation: after adding a field changes the receiver's
  shape, the installed optimized caller deoptimizes and resumes the original
  direct call, returning the correct field value.
- [ ] Carry typed slot representations and exact shape/version invalidation
  through the same region. This checkpoint still does not prove Request/Response
  continuity or assign HTTP throughput credit.

Formatter is outside this batch and was not run.

### VJ-ENG-B09-T05 promotion generation cancellation — 2026-08-30

- [x] Add an execution generation to the VM and capture it in every async
  mid-tier promotion.
- [x] Advance the generation during VM reset and reject stale completed
  promotions before executable-code publication.
- [x] Join, release, and clear pending promotion jobs during VM destruction.
- [x] Pass VM tests (`161/161`) and `git diff --check`.
- [x] Add explicit reset/module-replacement regression coverage that forces a
  worker completion after generation invalidation; the focused test passed
  `1/1` with the replacement module loaded before stale-result publication.
- [ ] Extend the guard to a module identity/version token and measure queue
  utilization under a multi-function real listener.

Formatter remains outside this batch and was not run.

### VJ-ENG-B09-T04 bounded asynchronous mid-tier queue — 2026-08-30

- [x] Replace the single pending promotion slot with a bounded queue of four
  in-flight jobs.
- [x] Replace per-promotion thread creation with a VM-owned persistent pool of
  two compiler workers consuming the ready queue through a condition variable.
- [x] Poll and publish all completed jobs from the VM owner thread while
  preserving worker/owner memory ordering and shutdown cleanup.
- [x] Cancel queued, not-yet-started promotions on VM reset; running workers
  remain protected by stale-result publication checks.
- [x] Pass VM tests (`163/163`), the focused generation regression (`1/1`), and
  the native pipeline (`275/275`) after the worker-pool change.
- [x] Add module-generation cancellation and stale-result rejection across VM
  reset/module replacement at the owner-side publication boundary.
- [ ] Measure queue utilization and compile overlap with a multi-function real
  listener workload before claiming compiler throughput credit.

This is a scheduler/root-lifecycle improvement derived from the Node/V8
background-compiler model. It does not by itself prove that VJ source execution
has V8-level tier quality or that the full VJBlog API has reached Node parity.
Formatter remains outside this batch and was not run.

Formatter remains outside this batch and was not run.

### VJ-ENG-B09-T03 asynchronous mid-tier promotion handoff — 2026-08-30

- [x] Clone the feedback vector before handing compilation to a worker.
- [x] Compile large mid-tier candidates off the VM/event-loop owner thread.
- [x] Publish or destroy `VjMidTierCode` only from the owner thread, including
  VM shutdown joining and cleanup.
- [x] Verify ReleaseFast real listener behavior: `30/30` HTTP 200 responses;
  trace shows schedule and asynchronous rejection without oversized code
  publication.
- [ ] Replace the single pending promotion with a bounded worker queue and
  owner-thread completion queue.
- [ ] Add cancellation/generation checks so stale compiled code cannot publish
  after module reset or invalidated feedback.

This closes the first owner-safe asynchronous handoff slice. It does not yet
claim Node/V8-level compiler parallelism or steady-state parity. Formatter
remains outside this batch and was not run.

### VJ-ENG-B09-T02 feedback-stable owner-thread admission — 2026-08-30

- [x] Add feedback-state admission for optimizing compilation; reject
  megamorphic/high-miss operation feedback before mid-tier compilation.
- [x] Add an owner-thread bytecode budget so large functions cannot synchronously
  monopolize the event-loop owner while the background compiler is absent.
- [x] Pass VM tests (`161/161`) and a freshly rebuilt ReleaseFast middleware
  listener (`30/30` HTTP 200, graceful shutdown).
- [x] Verify the tier trace rejects `createRequest` and `matchRouteInfo` with
  `owner_thread_bytecode_budget_exceeded` and performs no mid-tier compile.
- [ ] Replace this admission stop with a real owner-independent optimizing
  compiler queue and publish compiled code through an owner-safe handoff.

The c1 diagnostic sample measured about `10,298 req/s` native middleware,
`1,484 req/s` source VJ, and `2,706 req/s` Node Express. No parity or general
performance credit is assigned from one round. Formatter remains outside this
batch and was not run.

### B09 tier-controller negative result — 2026-08-30

- [x] Run the existing mid-tier against the same middleware control with
  formatter excluded.
- [x] Capture the real tier trace and identify the request-owner stall:
  `matchRouteInfo` compiled about `902KB` in `50.1 ms` and immediately
  deoptimized on `guard_failure_call`.
- [x] Reject the existing opt-in path as a performance solution: source was
  about `240 req/s` at c1 and native readiness was about `1.0 s` in the
  diagnostic run.
- [ ] Add V8-style feedback-stable admission, a fast low-cost baseline tier,
  and non-owner-thread optimizing compilation before enabling continuous
  managed-region execution.

This closes the diagnosis, not B09. The next implementation must fix tier
admission/compilation ownership generically; it must not add another
handler-specific inline pattern or hide the mid-tier behind a benchmark flag.
Formatter remains an independent lane and was not run.

### P3-01 package manifest Result boundary checkpoint — 2026-08-31

The package manifest contract is recorded in
[`vj-runtime-option-result-package-manifest-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manifest-contract-2026-08-31.md).
`package_load_manifest` now returns `VJPackageLoadResult` with explicit
`NONE`, `NOT_FOUND`, `READ_FAILED`, `INVALID_MANIFEST`, `INVALID_ARGUMENT`, and
`OUT_OF_MEMORY` states. A successful result carries the arena-owned package;
malformed or truncated manifests cannot escape as partial packages, and all
package-manager callers consume the explicit `value` field.

The owning native package test passed 36/36 package/lockfile tests and 53/53
CLI tests, including version-before-name parsing, missing-file classification,
truncated-manifest rejection, and invalid-argument rejection. This closes only
the package manifest-load boundary. Package save/lockfile/registry and manager
operation error classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package manager is a C++ tool
boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 package manifest save Result boundary checkpoint — 2026-08-31

The package manifest save contract is recorded in
[`vj-runtime-option-result-package-manifest-save-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manifest-save-contract-2026-08-31.md).
`package_save_manifest` now returns `VJPackageSaveResult` with explicit
`NONE`, `INVALID_ARGUMENT`, `OPEN_FAILED`, and `WRITE_FAILED` states. The save
path checks its arguments, file open, stream error, and close result; callers
consume the explicit error state rather than a boolean sentinel.

The owning native package test passed 38/38 package/lockfile tests and 54/54
CLI tests, including save/load round-trip and invalid-argument/missing-parent
negative cases. This closes only the package manifest-save boundary. Lockfile,
registry, manager operation error classification, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open. The package
manager is a C++ tool boundary with no VJ stdlib exposure, so a VJ VM/native
fixture is not applicable to this slice.

#### P3-01 package lockfile load Result boundary checkpoint — 2026-08-31

The package lockfile load contract is recorded in
[`vj-runtime-option-result-package-lockfile-load-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-lockfile-load-contract-2026-08-31.md).
`lockfile_load` now returns `VJLockfileLoadResult` with explicit `NONE`,
`NOT_FOUND`, `OPEN_FAILED`, `INVALID_LOCKFILE`, `INVALID_ARGUMENT`, and
`OUT_OF_MEMORY` states. Valid lockfile values are returned through the
arena-owned `value` field; invalid package names, versions, sources, integrity
values, and dependency lists fail closed without a nullable compatibility
entry point.

The owning native package test passed 39/39 package/lockfile tests and 54/54
CLI tests, including dependency-graph loading and missing, malformed, and
invalid-argument negative cases. This closes only the package lockfile-load
boundary. Lockfile save, registry, manager operation error classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. The package manager is a C++ tool boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package lockfile save Result boundary checkpoint — 2026-08-31

The package lockfile save contract is recorded in
[`vj-runtime-option-result-package-lockfile-save-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-lockfile-save-contract-2026-08-31.md).
`lockfile_save` now returns `VJLockfileSaveResult` with explicit `NONE`,
`INVALID_ARGUMENT`, `OPEN_FAILED`, and `WRITE_FAILED` states. The save path
checks its arguments, file open, stream error, and close result; package
manager install and update propagate a save failure instead of discarding it.

The owning native package test passed 39/39 package/lockfile tests and 54/54
CLI tests, including the dependency-graph save/load round-trip. This closes
only the package lockfile-save boundary. Registry and manager operation error
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package manager is a C++ tool boundary with no
VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package init Result boundary checkpoint — 2026-08-31

The package initialization contract is recorded in
[`vj-runtime-option-result-package-init-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-init-contract-2026-08-31.md).
`pm_init` now returns `VJPackageInitResult` with explicit `NONE`,
`INVALID_ARGUMENT`, `ALLOCATION_FAILED`, and `SAVE_FAILED` states. A
successful result carries the arena-owned package through `value`; invalid
manager input is rejected before dereference; allocation failure is distinct
from a failed manifest write; and the exact save diagnostic is propagated to
the result and the package manager error channel. The CLI consumes the
structured result directly.

The owning native package test passed 39/39 package tests, including default
initialization, invalid manager input, and an unwritable project-root negative
case. This closes only the package-init boundary. Registry and remaining
manager operation error classification, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open. The package manager is a
C++ tool boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 package install Result boundary checkpoint — 2026-08-31

The package installation contract is recorded in
[`vj-runtime-option-result-package-install-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-install-contract-2026-08-31.md).
`pm_install` now returns `VJPackageInstallResult` with explicit classifications
for invalid input, manifest/lockfile loading, frozen-lockfile validation,
lifecycle hooks, dependency installation, lockfile creation/graph collection,
lockfile saving, and postinstall failure. The structured manifest, lockfile,
and lockfile-save diagnostics are propagated without nullable or boolean
compatibility paths; the CLI consumes the result directly, while `pm_add`
explicitly consumes only its success value as a separate operation boundary.

The owning native package test passed 39/39 package tests and the CLI test
passed 56/56 tests, including successful installation, invalid manager input,
missing and malformed manifests, frozen-lockfile failure, registry failure,
and lifecycle/install coverage. This closes only the package-install boundary.
Remaining registry and manager operation classification, cancellation/fatal-
error expansion, and the aggregate P3-01 evidence gate remain open. The
package manager is a C++ tool boundary with no VJ stdlib exposure, so a VJ
VM/native fixture is not applicable to this slice.

#### P3-01 package add Result boundary checkpoint — 2026-08-31

The package-add contract is recorded in
[`vj-runtime-option-result-package-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-add-contract-2026-08-31.md).
`pm_add` now returns `VJPackageAddResult` with explicit classifications for
invalid input, manifest loading, dependency-name and constraint
allocation/parsing, dependency-list allocation, manifest saving, and
installation failure. Dependency-list allocation failure is reported before
the owner is mutated; the structured install result is propagated as
`INSTALL_FAILED`; and the CLI consumes the result directly. No nullable or
boolean compatibility path remains at the `pm_add` boundary.

The owning native package test passed 39/39 package tests and the CLI test
passed 57/57 tests, including runtime/dev dependency insertion and invalid
argument handling. This closes only the package-add boundary. Remaining
registry and manager operation classification, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open. The package
manager is a C++ tool boundary with no VJ stdlib exposure, so a VJ VM/native
fixture is not applicable to this slice.

#### P3-01 package remove Result boundary checkpoint — 2026-08-31

The package-remove contract is recorded in
[`vj-runtime-option-result-package-remove-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-remove-contract-2026-08-31.md).
`pm_remove` now returns `VJPackageRemoveResult` with explicit classifications
for invalid input, manifest loading, missing dependencies, and manifest saving
failure. The CLI consumes the structured result directly; success requires the
dependency to be found, removed, and persisted. No nullable or boolean
compatibility path remains at this boundary.

The owning native CLI test passed 58/58 tests, including successful removal,
runtime/development dependency behavior, invalid manager input, and a missing
dependency negative case. This closes only the package-remove boundary.
Remaining registry and manager operation classification, cancellation/fatal-
error expansion, and the aggregate P3-01 evidence gate remain open. The
package manager is a C++ tool boundary with no VJ stdlib exposure, so a VJ
VM/native fixture is not applicable to this slice.

#### P3-01 package update Result boundary checkpoint — 2026-08-31

The package-update contract is recorded in
[`vj-runtime-option-result-package-update-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-update-contract-2026-08-31.md).
`pm_update` now returns `VJPackageUpdateResult` with explicit classifications
for invalid input, manifest loading, missing named packages, dependency update
failure, and lockfile create/graph/save failures. Update-all now fails closed
when any requested dependency cannot be updated instead of silently returning
success; the CLI consumes the structured result directly.

The owning native CLI test passed 59/59 tests, including specific/all update
behavior and invalid manager/missing package negative cases. This closes only
the package-update boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package manager is a C++ tool boundary with no
VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package publish Result boundary checkpoint — 2026-08-31

The package-publish contract is recorded in
[`vj-runtime-option-result-package-publish-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-publish-contract-2026-08-31.md).
`pm_publish` now returns `VJPackagePublishResult` with explicit classifications
for invalid input, manifest loading, an unconfigured registry, and publish
failure. The CLI consumes the structured result directly. The focused
file-backed registry remains the only shipped publish lane; the public registry
endpoint is still unassigned and is not claimed closed by this task.

The owning native CLI test passed 60/60 tests, including file-registry publish
and install round-trip, invalid manager input, and unconfigured-registry
negative coverage. This closes only the package-publish boundary. Remaining
public-registry assignment, manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. The package manager is a C++ tool boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 registry publish Result boundary checkpoint — 2026-08-31

The low-level registry-publish contract is recorded in
[`vj-runtime-option-result-registry-publish-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-publish-contract-2026-08-31.md).
`registry_publish_package` now returns `VJRegistryPublishResult` with explicit
classifications for invalid arguments, unsupported registries, registry and
package directory failures, existing-package removal, source copying,
manifest saving, and missing main files. `pm_publish` propagates the exact
diagnostic through its structured result. The focused file-backed registry is
the only shipped publish lane; the public registry endpoint remains
unassigned.

The owning native CLI test passed 61/61 tests, including file-registry publish
and install round-trip and invalid-argument coverage. This closes only the
low-level registry-publish boundary. Remaining public-registry assignment,
manager operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package manager is a C++ tool
boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 package script run Result boundary checkpoint — 2026-08-31

The package-script-run contract is recorded in
[`vj-runtime-option-result-package-run-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-run-contract-2026-08-31.md).
`pm_run` now returns `VJPackageRunResult` with explicit classifications for
invalid input, manifest loading, absent scripts, missing script names, and
execution failure, while preserving the script process exit code. The CLI
returns the script's non-zero exit code and uses status 1 for setup failures;
no nullable or integer-sentinel compatibility path remains at this boundary.

The owning native CLI test passed 62/62 tests, including named-script
execution, invalid manager input, and missing-script negative coverage. This
closes only the package-script-run boundary. Remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package manager is a C++ tool
boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 outdated-package Result boundary checkpoint — 2026-08-31

The outdated-package contract is recorded in
[`vj-runtime-option-result-package-outdated-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-outdated-contract-2026-08-31.md).
`pm_outdated` now returns `VJPackageOutdatedResult` with `outdated_count` and
explicit invalid-input and manifest-load errors. Empty dependency sets remain
successful checks, while missing installed packages and unavailable latest
metadata remain reportable `unknown` states. The CLI consumes the structured
result and exits non-zero for setup failures.

The owning native CLI test passed 63/63 tests, including empty-dependency,
invalid-manager, and missing-manifest coverage. This closes only the
outdated-package boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package manager is a C++ tool boundary with no
VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package audit Result boundary checkpoint — 2026-08-31

The package-audit contract is recorded in
[`vj-runtime-option-result-package-audit-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-audit-contract-2026-08-31.md).
`pm_audit` now returns `VJPackageAuditResult` with vulnerability and scanned
package counts plus explicit invalid-input and manifest-load errors. The CLI
consumes the structured result and exits non-zero for setup failures; zero
findings remain a successful audit result.

The owning native CLI test passed 64/64 tests, including clean audit output,
invalid manager input, and missing-manifest negative coverage. This closes only
the package-audit boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package manager is a C++ tool boundary with no
VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package cache clean Result boundary checkpoint — 2026-08-31

The package-cache-clean contract is recorded in
[`vj-runtime-option-result-package-cache-clean-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-cache-clean-contract-2026-08-31.md).
`pm_cache_clean` now returns `VJPackageCacheCleanResult` with removed-entry
count plus explicit invalid-input, cache-scan, removal, and recreation
failures. Absent and empty caches remain successful no-op results. The CLI
consumes the structured result and exits non-zero for cleanup failures instead
of printing success after a failed operation.

The owning native CLI test passed 65/65 tests, including missing-cache no-op,
one-entry cleanup with returned count, invalid cache-path negative coverage,
and the existing CLI cleanup path. This closes only the package-cache-clean
boundary. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. The package manager is a C++ tool boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package list Result boundary checkpoint — 2026-08-31

The package-list contract is recorded in
[`vj-runtime-option-result-package-list-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-list-contract-2026-08-31.md).
`pm_list` now returns `VJPackageListResult` with installed-package count plus
explicit invalid-input, project-manifest, package-scan, and installed-manifest
load failures. Empty package directories remain successful results. The CLI
consumes the structured result and exits non-zero for listing failures instead
of reporting a failed scan as an empty list.

The owning native CLI test passed 66/66 tests, including invalid manager input,
missing project manifest, empty package directory, one installed package, and
the existing CLI list and `ls` alias paths. This closes only the package-list
boundary. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. The package manager is a C++ tool boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package create Result boundary checkpoint — 2026-08-31

The package-create contract is recorded in
[`vj-runtime-option-result-package-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-create-contract-2026-08-31.md).
`package_create` now returns `VJPackageCreateResult`, requiring a valid arena,
non-empty package name, and successful package-object, name, and scripts-table
allocation. The manifest parser and `pm_init` consume the structured result;
nullable construction status is no longer used as the failure contract.

The owning native package tests passed 40/40, including normal construction and
invalid arena/name/length rejection. The package-manager CLI tests passed
67/67, including initialization and construction-failure propagation. This
closes only the package-create boundary. Remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package API is a C++ boundary
with no VJ stdlib exposure, so a VJ VM/native fixture is not applicable to
this slice.

#### P3-01 package dependency add Result boundary checkpoint — 2026-08-31

The dependency-add contract is recorded in
[`vj-runtime-option-result-package-dependency-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-dependency-add-contract-2026-08-31.md).
`package_add_dependency` now returns `VJPackageDependencyAddResult` with
explicit `INVALID_ARGUMENT` and `ALLOCATION_FAILED` states. The manifest
parser and `pm_add` consume `value`, so dependency-list allocation failure is
not collapsed into an unclassified boolean sentinel.

The owning native package tests passed 39/39, and the package-manager CLI tests
passed 67/67, including runtime/development dependency addition, invalid-input
rejection, and package-add failure propagation. This closes only the
package-dependency add boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package API is a C++ boundary with no VJ
stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package dependency lookup Result boundary checkpoint — 2026-08-31

The dependency-lookup contract is recorded in
[`vj-runtime-option-result-package-dependency-lookup-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-dependency-lookup-contract-2026-08-31.md).
`package_get_dependency` now returns `VJPackageDependencyLookupResult` with
the matched runtime or development dependency in `value`, explicit
`INVALID_ARGUMENT` and `NOT_FOUND` states, and a null success message. The
caller test no longer interprets a bare nullable pointer as both absence and
failure.

The owning native package tests passed 39/39, including runtime dependency
lookup, missing dependency, and invalid-package negative coverage. This closes
only the package-dependency lookup boundary. Remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package API is a C++ boundary
with no VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this
slice.

#### P3-01 lockfile create Result boundary checkpoint — 2026-08-31

The lockfile-create contract is recorded in
[`vj-runtime-option-result-lockfile-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-create-contract-2026-08-31.md).
`lockfile_create` now returns `VJLockfileCreateResult`, distinguishing invalid
arena input from lockfile allocation failure. `lockfile_load`, install, and
update consume the structured value, so nullable lockfile construction status
is not used as an unclassified failure sentinel.

The owning native package tests passed 41/41, including normal construction and
invalid-arena rejection. The package-manager CLI tests passed 67/67, including
lockfile creation through install and update flows. This closes only the
lockfile-create boundary. Remaining lockfile entry mutation, registry and
manager operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package API is a C++ boundary
with no VJ stdlib exposure, so a VJ VM/native fixture is not applicable to
this slice.

#### P3-01 lockfile entry add Result boundary checkpoint — 2026-08-31

The lockfile-entry-add contract is recorded in
[`vj-runtime-option-result-lockfile-entry-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-entry-add-contract-2026-08-31.md).
`lockfile_add_entry` now returns `VJLockfileEntryAddResult`, distinguishing
invalid lockfile/entry/arena input from entry-list allocation failure.
Lockfile loading and installed-package lockfile collection consume the result
and stop on append failure instead of continuing through a null allocation.

The owning native package tests passed 43/43, including successful entry append
and invalid lockfile/arena rejection. The package-manager CLI tests passed
67/67, including lockfile generation through install and update. This closes
only the lockfile-entry-add boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package API is a C++ boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 lockfile entry lookup Result boundary checkpoint — 2026-08-31

The lockfile-entry lookup contract is recorded in
[`vj-runtime-option-result-lockfile-entry-lookup-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-entry-lookup-contract-2026-08-31.md).
`lockfile_get_entry` now returns `VJLockfileEntryLookupResult`, distinguishing
invalid lockfile/name/length input from a valid lookup miss. Collection,
frozen validation, install, and update consume the structured result; missing
entries remain normal misses while invalid query state propagates.

The owning native package tests passed 43/43, including hit, missing-entry,
null-lockfile, and zero-length-name cases. The package-manager CLI tests passed
67/67, including frozen/install/update lockfile paths. This closes only the
lockfile-entry lookup boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package API is a C++ boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 version parse Result boundary checkpoint — 2026-08-31

The version-parse contract is recorded in
[`vj-runtime-option-result-version-parse-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-parse-contract-2026-08-31.md).
`version_parse` now returns `VJVersionParseResult`, distinguishing invalid
arguments from invalid format and constructing the parsed value transactionally
without a nullable output pointer or partial writes. Version-constraint,
manifest, and lockfile parsing consume the structured result.

The owning native package tests passed 44/44, including supported version forms
and invalid argument, malformed component, and trailing-input cases. The
package-manager CLI tests passed 67/67, including manifest, lockfile,
install, and update callers. This closes only the version-parse boundary.
Remaining registry and manager operation classification, cancellation/fatal
error expansion, and the aggregate P3-01 evidence gate remain open. The
package API is a C++ boundary with no VJ stdlib exposure, so a VJ VM/native
fixture is not applicable to this slice.

#### P3-01 version constraint parse Result boundary checkpoint — 2026-08-31

The version-constraint contract is recorded in
[`vj-runtime-option-result-version-constraint-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-constraint-contract-2026-08-31.md).
`version_constraint_parse` now returns `VJVersionConstraintParseResult`,
distinguishing invalid arguments, invalid constraint syntax, and arena
allocation failure. Recursive AND-chain parsing propagates child failures
instead of returning a partially linked constraint. Manifest dependency
parsing and `pm_add` consume the structured result.

The owning native package tests passed 45/45, including exact/operator/star/
compound success and invalid argument, missing-version, and invalid-compound
cases. The package-manager CLI tests passed 67/67, including manifest and
package-add callers. This closes only the version-constraint boundary.
Remaining registry and manager operation classification, cancellation/fatal
error expansion, and the aggregate P3-01 evidence gate remain open. The
package API is a C++ boundary with no VJ stdlib exposure, so a VJ VM/native
fixture is not applicable to this slice.

#### P3-01 version to string Result boundary checkpoint — 2026-08-31

The version-formatting contract is recorded in
[`vj-runtime-option-result-version-to-string-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-to-string-contract-2026-08-31.md).
`version_to_string` now returns `VJVersionToStringResult`, distinguishing
invalid arguments, fixed-buffer format overflow, and arena allocation failure.
It checks the required `snprintf` length before copying, and constraint
serialization consumes the structured result instead of passing a null version
string onward.

The owning native package tests passed 46/46, including simple and prerelease
success plus invalid version and arena arguments. The package-manager CLI tests
passed 67/67, including constraint serialization and package-manager callers.
This closes only the version-formatting boundary. Remaining registry and
manager operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package API is a C++ boundary
with no VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this
slice.

#### P3-01 version constraint to string Result boundary checkpoint — 2026-08-31

The constraint-formatting contract is recorded in
[`vj-runtime-option-result-version-constraint-to-string-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-constraint-to-string-contract-2026-08-31.md).
`version_constraint_to_string` now returns
`VJVersionConstraintToStringResult`, distinguishing invalid arguments, unknown
or oversized formatting, and arena allocation failure. Recursive formatting
propagates child results and checks bounded `snprintf` lengths. Manifest saving
consumes the result and returns `CONSTRAINT_FORMAT_FAILED` instead of replacing
a failed dependency constraint with `"*"`.

The owning native package tests passed 47/47, including constraint formatting,
invalid arguments, and unknown operators. The package-manager CLI tests passed
67/67, including manifest and package-add callers. This closes only the
constraint-formatting boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package API is a C++ boundary with no VJ stdlib
exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 registry package install Result boundary checkpoint — 2026-08-31

The internal registry-install contract is recorded in
[`vj-runtime-option-result-registry-install-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-install-contract-2026-08-31.md).
`registry_install_package` now returns `VJRegistryInstallResult`: successful
reuse or installation carries the resolved version in the result, while
invalid input and unavailable staged/cache/file-registry packages are explicit
failures. All install, transitive-install, and update callers consume the
structured result; no nullable version output parameter remains.

The owning native package-manager test passed 66/66 tests, including
staged/file-registry installation and update success paths, missing-registry
failure, transitive installation, and package-manager failure propagation.
This closes only the internal registry-install boundary. Remaining registry
and manager operation classification, cancellation/fatal-error expansion, and
the aggregate P3-01 evidence gate remain open. The package manager is a C++
tool boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 registry metadata Result boundary checkpoint — 2026-08-31

The internal metadata-fetch contract is recorded in
[`vj-runtime-option-result-registry-metadata-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-metadata-contract-2026-08-31.md).
`registry_fetch_metadata` now returns `VJRegistryMetadataResult` for installed,
cache, and file-registry lookup paths. It explicitly classifies invalid input,
missing metadata, and an unreadable existing manifest; cache and registry
matches now honor the optional version constraint just like installed matches.
`pm_outdated` consumes the result value, preserving unavailable latest metadata
as an unknown report rather than a fabricated version or execution failure.

The owning native package-manager test passed 66/66 tests, including
empty-dependency outdated success, staged/file-registry installation and update
paths, and missing-source failure propagation. This closes only the internal
registry-metadata boundary. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. The package manager is a C++ tool boundary with no
VJ stdlib exposure, so a VJ VM/native fixture is not applicable to this slice.

#### P3-01 package manager create Result boundary checkpoint — 2026-08-31

The package-manager-create contract is recorded in
[`vj-runtime-option-result-package-manager-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manager-create-contract-2026-08-31.md).
`pm_create` now returns `VJPackageManagerCreateResult`, classifying invalid
arena input, manager allocation, registry configuration, and installed-cache
allocation failures. All callers consume the result value explicitly; no
nullable manager pointer is used as an unclassified failure sentinel.

The owning native package-manager tests passed 67/67 CLI tests and 39/39
package tests, including configured/default creation, invalid-arena negative
coverage, staged/file-registry installation, and failure propagation. This
closes only the package-manager-create boundary. Remaining registry and
manager operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. The package manager is a C++ tool
boundary with no VJ stdlib exposure, so a VJ VM/native fixture is not
applicable to this slice.

#### P3-01 database blob-value Option boundary checkpoint — 2026-08-31

The accepted blob-value slice is recorded in
[`vj-runtime-option-result-database-blob-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-blob-value-contract-2026-08-31.md).
The public `std.db.getBlobResult` boundary now returns canonical
`Option<any>` carrying the first-class `std.bytes` value. Non-empty blobs keep
their bytes, empty blobs remain `Some(bytes(0))`, and SQL NULL, invalid columns,
invalid results, or allocation failures return `Option::None`.

The direct bytecode VM and separately built native fixture passed real SQLite
non-empty, empty, NULL, invalid-column, and invalid-result cases; the database
inventory check passed with 41 public functions and the checked blob builtin
registered in LLVM. The VM path constructs a GC-owned `VjBytes`; the native
path copies into the established bytes handle table and releases the driver
allocation. Package migration, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.

### B09 feedback admission root-cause correction — 2026-08-30

- [x] Remove the `baseline_compile_attempted` early return from invocation
  feedback collection. The old condition stopped all feedback sampling as soon
  as baseline code was installed, so the background mid-tier had no continuing
  invocation/operation input on the real execution path.
- [x] Rebuild and run `make check-vj-baseline-tier`; the real fixture emitted
  `mid_tier_scheduled` for `branchValue` and `loopValue`, and an asynchronous
  `mid_tier_compiled_async` event for `branchValue` without a synchronous owner
  thread compile.
- [ ] Extend this admission and tier-up contract to the real HTTP handler frame
  entry; the current evidence is VM bytecode feedback, not Express promotion or
  Node-parity credit.

Formatter is independent and was not run.

### VJ-ENG-B00-T02 native executable artifact cache — 2026-08-30

- [x] Cache the final native executable in the existing fingerprinted native
  cache namespace and restore it before LLVM codegen/linking.
- [x] Preserve the sidecar-output boundary by disabling the final artifact
  shortcut when a metadata sidecar is requested.
- [x] Verify with two identical O2 API/migration builds: the second native
  stages completed in `3.8 ms` (`api`) and `3.6 ms` (`migrate`), compared with
  first-build native stages of `3020.0 ms` and `537.2 ms`.
- [x] Remove the unnecessary `O2+` policy gate from the executable manifest
  path and verify two identical O0 builds; the second build printed
  `Cache: native artifact hit` before frontend phases.
- [ ] Move validation ahead of parsing/semantic/IR phases with a manifest of
  transitive sources and complete runtime/compiler ABI identity.

This is a compiler/runtime foundation change; VJBlog and VJ Express sources
were not modified. Formatter is independent and was not run.

### VJ-ENG-B00-T03 frontend artifact-manifest cache frontier — 2026-08-30

- [x] Add a generic `.vjmanifest` beside optimized native executables.
- [x] Bind the manifest to compiler identity, version, optimization level,
  target, debug mode, stdlib identity, CLI inputs, and recorded source-module
  content hashes.
- [x] Validate the manifest before frontend arena creation and fail closed when
  the output, manifest, compiler identity, or any recorded source changes.
- [x] Rebuild the compiler and run two identical real VJBlog API/migration
  builds; the second invocation printed `Cache: native artifact hit` for both
  outputs and emitted no Phase 1/2/3 lines.
- [ ] Extend the identity with dependency search configuration and complete
  runtime ABI inputs, then add source-change and transitive-dependency
  invalidation fixtures.
- [ ] Replace this compiler cache with a validated prepared startup image for
  packaged server startup; no startup-performance credit is assigned here.

This closes the frontend cache frontier for the current conservative manifest,
not V8-style heap/module snapshot reuse. VJBlog and VJ Express sources were
not modified. Formatter is independent and was not run.

### VJ-ENG-B00-T04 Node/V8 mechanism alignment audit — 2026-08-30

- [x] Map Node startup snapshot preparation/restore and compatibility checks
  to VJ startup-image v1/v2 boundaries.
- [x] Map Sparkplug's low-cost baseline and builtin-delegation model to the
  VJ baseline frame, OSR, and shared runtime builtin boundaries.
- [x] Map Maglev's compact SSA/CFG middle tier to VJ mid-tier feedback,
  background compilation, installation, and deoptimization requirements.
- [x] Map libuv's owner-loop and off-loop blocking-work rule to VJ event-loop
  and task runtime ownership.
- [x] Turn the baseline scheduling mapping into a focused VJ contract: stable
  mid-tier requests are always queued to the background worker, including
  small functions; owner-thread synchronous mid-tier compilation is removed.
- [x] Verify the real baseline fixture with mid-tier enabled: the trace emits
  `mid_tier_scheduled`; when the worker finishes before the short-lived
  process exits, completion is `mid_tier_compiled_async`, never synchronous,
  and the fixture completes without a bailout.
- [ ] Turn the remaining mappings into focused VJ contracts with measured compile,
  install, deopt, startup, and loop-stall evidence; documentation mapping is
  not implementation or Node-parity evidence.

Reference material: [Node V8 APIs](https://nodejs.org/api/v8.html), [Node CLI
snapshot options](https://nodejs.org/api/cli.html), [Node single executable
applications](https://nodejs.org/api/single-executable-applications.html),
[V8 Sparkplug](https://v8.dev/blog/sparkplug), [V8
Maglev](https://v8.dev/blog/maglev), and [libuv threads](https://docs.libuv.org/en/stable/guide/threads.html).
Formatter is independent and was not run.

### VJ-ENG-B00-T01 native build cache frontier — 2026-08-30

- [x] Re-run an identical O2 native API/migration build after the first build.
- [x] Confirm native object/link cache reuse: `api` native stage `537.2 ms`,
  `migrate` native stage `241.0 ms`.
- [x] Confirm the remaining rebuild: parsing, semantic analysis, and IR
  generation still execute on every invocation; `api` codegen remained
  `2296.2 ms`.
- [ ] Add a generic native artifact manifest keyed by transitive source
  identities, compiler/runtime ABI identity, target, optimization level, and
  prebuilt stdlib identity; validate it before frontend materialization.

This is a foundational compiler/build task and intentionally does not modify
VJBlog or VJ Express. Formatter is independent and was not run.

### VJ-ENG-B05-T05N O2 AOT steady-state revalidation — 2026-08-30

- [x] Rebuild the real VJBlog API with `vjblog/scripts/build-api.mjs` and
  verify the compiler reports `Opt: O2`.
- [x] Run two identical native rounds of 30 requests at concurrency 1:
  cold-cache `1247.1 req/s`, p95 `0.901 ms`; warm-cache `1280.9 req/s`, p95
  `0.835 ms`; all `60/60` responses were HTTP 200 and both processes shut down
  gracefully.
- [x] Capture the request profile: dispatch `0.643–0.650 ms`, `665` boxed
  values and `539` stored roots per request; across 30 requests, `2304` boxed
  values, `448` arrays, and `404` objects were reclaimed.
- [ ] Replace the whole-handler managed Request/Response path with a typed
  lowering and remove per-request boxing at the compiler/runtime ownership
  boundary.

This closes the O0 measurement question but leaves the principal Node gap
open. Formatter is independent and was not run.

### VJ-ENG-B09-T03 real VJBlog route-plan admission audit — 2026-08-30

- [x] Run an isolated native VJBlog listener with route-plan debug enabled.
- [x] Confirm `/health` and `/api/posts` hit the route plan but remain
  `frame=0`, using the ordinary `Request/Response` handler ABI.
- [x] Confirm `10/10` HTTP 200 responses, graceful shutdown, and dispatch
  averaging `0.802 ms` versus reply transport `0.018 ms`.
- [ ] Add a generic, semantically guarded handler frame/sink sidecar path for
  eligible handlers, with exact deoptimization to the canonical dispatcher.
- [ ] Re-run the same VJBlog/Node A/B at concurrency `1`, `4`, `16`, and `64`
  before assigning parity credit.

This audit closes the claim that route-plan lookup itself is the main gap. It
does not close the managed handler call graph. Formatter remains an
independent lane and was not run.

### B09 source/native middleware owner separation — 2026-08-30

- [x] Run the same two-round c8 middleware workload across Node Express, VJ
  source, VJ native, and raw-frame controls.
- [x] After removing the extra bare TCP probe, observe Node Express about
  `17.5k req/s`, VJ source about `2.1k req/s`, and VJ native about `39.4k
  req/s`; all response assertions passed.
- [x] Confirm the next performance owner is the VM/source managed-call and
  tagged-value boundary rather than the native transport route plan.
- [x] Remove the extra bare TCP readiness probe from the harness. It created an
  idle libhv parser connection and inflated application-ready time by about
  10 seconds. The corrected two-round native middleware lane reached ready in
  about `541 ms` with a `2.9 ms` listener trace; remaining pre-main/process
  startup attribution is still separate and open.
- [ ] Continue B09-T01/T02 with a VM-owned typed frame, feedback guards,
  unboxed fields, and exact deoptimization.

Formatter remains outside this batch and was not run.

### B09-T01 feedback-vector slot lookup — 2026-08-30

- [x] Add an owner-local bytecode-offset slot table for runtime operation
  feedback; hot observations no longer linearly rescan prior operations.
- [x] Preserve operation inspection order, shape/call-target feedback, miss
  accounting, and exact deoptimization offsets.
- [x] Pass the VM feedback/tiering suite (`161/161`) and the native pipeline
  (`275/275`); formatter remains outside both lanes.
- [ ] Continue the larger B09-T01 work: connect the slot record to a continuous
  managed Express handler region with representation guards and exact deopt.

### B05 managed transport policy epoch cache — 2026-08-30

- [x] Cache normalized `VJBLOG_CORS_ORIGIN` and `VJ_ENV` in stable transport
  policy cells keyed by `std.env.generation()`.
- [x] Preserve explicit environment mutation invalidation and all existing
  origin, HTTPS, body-size, and rate-limit decisions.
- [x] Pass `zig build`, rebuild the O2 VJBlog API/migration artifacts, and pass
  the real JWT HTTP listener integration, including Bearer auth, refresh
  rotation/replay rejection, logout, cookie-only rejection, telemetry, and
  exact CORS preflight behavior.
- [ ] Measure an alternating identical before/after listener benchmark before
  assigning isolated throughput credit.

This removes process-configuration reads and normalization from the steady
request path. It does not close the generic managed Request/Response ABI or
the continuous optimizing region. Formatter remains outside this batch and
was not run.

### VJ-ENG-B11-T03 — Owner-local HTTP request-context recycling — 2026-08-30

- [x] Separate the long-lived listener from one-shot native HTTP frame
  contexts and recycle completed contexts on the owning thread, following the
  libuv handle/request lifetime boundary.
- [x] Retain request-local vector/string capacity while clearing borrowed
  transport views, managed value handles, and frame release callbacks before
  reuse; overflow falls back to ordinary destruction.
- [x] Verify Debug and ReleaseFast builds plus the C++20 runtime/GC/VM suite;
  the focused suite passed `7417/7417` and a freshly re-linked ReleaseFast
  VJBlog listener completed `30/30` HTTP 200 requests with graceful shutdown.
  The verified sample measured `758.8 req/s` at c1 and `766.4 req/s` at c16;
  without an alternating identical before/after control, no throughput credit
  is assigned. The earlier `94.6 req/s` sample was invalid for attribution
  because it used a stale API executable and is not retained as evidence.
- [x] Keep formatter outside this batch; it was not run.

This closes the request-record allocator ownership slice only. It does not
close the larger managed Request/Response ABI, worker-pool topology, or
continuous optimizing region that still separates VJ from Node/V8.

### VJ-ENG-B06 native request-shape lookup fast path — 2026-08-30

- [x] Cache stable `Request` and `RequestRoute` introspection ids per owner
  thread after metadata registration.
- [x] Preserve retry behavior for an unresolved id and keep lazy frame field
  materialization unchanged.
- [x] Pass Debug and ReleaseFast `zig build` with formatter excluded.
- [ ] Run an alternating real VJBlog listener A/B with identical artifacts and
  database state before assigning throughput or latency credit.
- [ ] Continue toward a generic typed managed route region; do not treat type-id
  caching as a substitute for unboxing, escape analysis, or deoptimization.

Formatter remains outside this batch and was not run.

### VJ-ENG-B12-T01 — Single-query public pagination projection — 2026-08-30

- [x] Replace the public posts list's sequential `COUNT(*)` plus page query
  with one SQLite query using `COUNT(*) OVER()`.
- [x] Preserve the existing response shape, page clamping, empty-page behavior,
  database-error response, and managed row projection.
- [x] Rebuild the ReleaseFast VJBlog API and verify the real listener returned
  `30/30` HTTP 200 responses at c1 and c16; the C++20 runtime suite passed
  `7280/7280`.
- [ ] Run an alternating before/after benchmark with identical artifacts and
  database state before assigning isolated performance credit.

This removes one database/result boundary from the public posts path, but it
does not close the generic Request/Response ABI or native route-plan fallback.
Formatter remains outside this batch and was not run.

### VJ-ENG-B05 configuration cache with environment-generation invalidation — 2026-08-30

- [x] Add a platform-owned monotonic environment mutation generation.
- [x] Expose it through the `std.env` owning-module builtin contract for both
  VM and LLVM/native execution.
- [x] Cache VJBlog `BlogConfig` by generation and preserve invalidation after
  explicit environment mutation.
- [x] Pass `zig build`, source-mode VJBlog listener acceptance, and 30/30 HTTP
  200 request verification without running formatter tests.
- [x] Record the measured source listener result: about `1,491` requests/s,
  p50 `8.06 ms`, p95 `11.77 ms`.
- [ ] Measure an alternating before/after run with identical warmed artifacts
  before assigning an isolated percentage improvement.
- [ ] Continue with the generic managed request/response ABI and optimizing
  region; do not replace this task with more handler-specific inline shapes.

Formatter remains outside this batch and was not run.

### VJ-ENG-B09 generic baseline entry metadata cache — 2026-08-30

- [x] Store validated baseline entry metadata on the owning `VjFunction` after
  baseline compilation, including code identity, slot/local counts, and the
  bytecode entry offset.
- [x] Reuse the cached metadata from generic baseline closure calls while
  retaining the existing function/module/code identity validation and fallback
  behavior. Do not bypass native-tier feedback admission or async promotion.
- [x] Add a focused direct-call regression proving the cached plan matches the
  installed baseline code and slot metadata; it passed `1/1`.
- [x] Pass the complete VM suite: `167/167` on macOS Debug.
- [x] Keep formatter outside the implementation and verification lane; it was
  not run.
- [ ] Measure an alternating trace-free VJBlog source listener A/B with
  identical artifacts and database state before assigning throughput credit.

This closes one generic call-boundary lookup cost. It does not close the
continuous managed Request/Response region, typed-slot propagation, or the
remaining source-execution gap against Node/V8.

### Baseline metadata-cache diagnostic — 2026-08-30

- [x] Run the existing five-pair baseline fixture after the cache change:
  interpreter median `6465.271 ms`, baseline-tier median `100.456 ms`,
  harness ratio `64.359x`.
- [x] Keep the result as a baseline-tier diagnostic only; the harness has no
  cache-disable switch, so it does not isolate the metadata-cache contribution.
- [x] Add an isolated cache-on/cache-off control: cache enabled measured
  `100.458 ms` median and disabled measured `99.775 ms` median over five
  interleaved pairs.
- [x] Record the negative result: the approximately `0.68%` difference is
  within fixture noise and slightly favors cache-off, so this slice receives
  no performance credit.
- [ ] Run an alternating real VJBlog source listener A/B before deciding
  whether the metadata cache should remain in the production path.

Formatter remains outside this diagnostic and was not run.

### VJ-ENG-B10-T02 dynamic integer leaf arity expansion — 2026-08-30

- [x] Extend the generic monomorphic dynamic-call inline boundary from one
  argument to two integer arguments for a bounded `local0 op local1` leaf.
- [x] Preserve exact target guards and deoptimization state, with ordinary
  known-target dispatch for unsupported or unstable cases.
- [x] Verify the dynamic-call graph regression (`1/1`) and complete VM suite
  (`167/167`) on macOS Debug.
- [x] Keep formatter outside this implementation and verification lane; it
  was not run.
- [ ] Measure an alternating real VJBlog listener A/B before assigning
  throughput or latency credit.
- [ ] Continue generic typed Request/Response region work; do not add
  VJBlog-specific inline patterns.

This broadens the reusable call-site optimization but does not close the
startup-image, managed HTTP ABI, or full optimizing-tier gaps.

### VJ-ENG-B10 monomorphic dynamic leaf inlining — 2026-08-30

- [x] Use shared runtime call-target feedback to recognize a monomorphic
  same-module function/closure target at a dynamic call site.
- [x] Inline only bounded one-argument integer leaf bytecode and retain an
  exact call-target guard; preserve the known-target path for unstable or
  unsupported cases.
- [x] Add graph assertions proving the target guard and arithmetic node are
  emitted while `CALL_KNOWN_TARGET` is absent; focused regression passed `1/1`.
- [x] Pass the complete VM suite: `167/167` on macOS Debug.
- [x] Keep formatter outside this implementation and verification lane; it
  was not run.
- [ ] Run an alternating real VJBlog listener A/B with identical artifacts,
  database state, and warm-up policy before assigning performance credit.
- [ ] Extend the generic region to typed Request/Response operations, object
  shape propagation, and allocation/escape elimination.

This closes one feedback-driven dynamic-call activation cost. It does not
close startup compilation, the managed Request/Response ABI, or the full
V8-equivalent optimizing pipeline.

### VJ-ENG-B11 typed error middleware and route-plan ownership — 2026-08-30

- [x] Validate typed error middleware against the existing three-aggregate
  native ABI and invoke the cached direct target with `HttpError`, `Request`,
  and `Response` values.
- [x] Accept static frame/sink decision sidecars in the same error state
  machine, including synchronous error response commitment.
- [x] Keep observable route-level managed middleware on the canonical
  dispatcher; admit only verified frame/sink route middleware to the native
  route plan.
- [x] Align native static error serialization with the canonical response
  schema by emitting `details:{}`.
- [x] Pass `zig build` and the real listener gate
  `make check-native-http-middleware-plan` on macOS arm64.
- [x] Keep formatter outside this implementation and verification lane; it
  was not run.
- [ ] Add multi-round alternating VJBlog listener evidence before assigning
  throughput or latency credit.
- [ ] Continue generic managed Request/Response region optimization and
  background optimizing compilation; this task does not close Node/V8 parity.

This closes the error-middleware ABI and route-plan ownership correctness
boundary. It carries no performance credit until the real VJBlog A/B is run.

### VJ-ENG-B12 startup snapshot architecture reset — 2026-08-30

- [x] Confirm from the owning implementation that `.vjimg` currently stores
  only a validated linked-bytecode payload, not a prepared VM/heap snapshot.
- [x] Confirm from the application runner that every startup still creates a
  VM, loads the module, and executes linked module initializers.
- [x] Separate the three mechanisms that must not be conflated: bytecode
  artifact loading, compile/code cache, and relocatable prepared runtime
  snapshot.
- [x] Define the versioned startup-image v2 header and target/runtime identity
  contract; incompatible images are rejected before state restore.
- [x] Add a build-time preparation API that executes only explicitly policy-
  approved initializers, uses a zero-capability default VM, and records a
  relocatable state graph rather than raw pointers.
- [x] Add runtime restore plus a mandatory `__vj_deserialize_main` boundary
  before external resources are opened and the listener is started.
- [x] Reject non-relocatable global values during preparation; process-local
  resources remain unavailable under the default zero-capability VM and any
  unsupported state fails closed.
- [x] Add a strict primitive source/image round-trip gate proving the selected
  canonical global is captured, `__vj_deserialize_main` observes the restored
  value, and the ordinary `source-main` side effect is absent from image runs.
- [ ] Extend source/image equivalence tests to globals, module bindings, errors,
  side effects, and two-process isolation after restore.
- [ ] Measure alternating real VJBlog source-vs-prepared-image cold and warm
  rounds, including pre-main, VM restore, module restore, deserialize-main, and
  listener-ready timestamps.
- [ ] Assign performance credit only from the controlled real-listener A/B;
  formatter stays outside this batch and must not run as part of these gates.

This is the primary startup architecture task. Handler-level optimization,
middleware specialization, and formatter work must not be used to close or
substitute for it.

### VJ-ENG-B12-SNAPSHOT-T01 explicit startup-image capability boundary — 2026-08-30

- [x] Add explicit v1 `LINKED_BYTECODE` payload capability.
- [x] Reserve `PREPARED_STATE` for the v2 restore protocol.
- [x] Reject unknown, missing, or prepared-state capabilities in the v1
  reader instead of treating them as bytecode.
- [x] Verify `zig build`, the complete VM suite (`167/167`), and
  `git diff --check` on macOS arm64.
- [x] Keep formatter outside this implementation and verification lane; it
  was not run.
- [ ] Implement the actual v2 relocatable prepared-state section and restore
  protocol; this checkpoint has no performance credit.

This closes only the format-safety boundary. It does not claim that VJ has a
Node/V8 startup snapshot yet.

### VJ-ENG-B12-SNAPSHOT-T02 prepared container and primitive state codec — 2026-08-30

- [x] Add a v2 prepared-image container with independent bytecode/state
  lengths, flags, and CRC validation.
- [x] Add a relocatable primitive-state codec for null, bool, inline-int,
  double, and string values; no `VjValue` pointer bits are persisted.
- [x] Add explicit application/module global selection and require serialized
  names to already be published by the canonical VM loader during restore.
- [x] Keep unsupported values and unknown payloads fail-closed; do not skip
  builtin/function/resource state silently.
- [x] Pass `zig build` and `git diff --check` on macOS arm64; formatter was
  not run.
- [x] Connect v2 restore to `application_runner` after canonical module
  loading, initializer ordering, and target validation; malformed or
  cross-target v2 images fail closed rather than falling back to v1.
- [x] Add the dedicated `deserialize-main` ownership boundary and move
  process-local setup after state restoration; prepared images require the
  `__vj_deserialize_main` handoff and the runner skips ordinary top-level
  execution for this mode.
- [ ] Add source/image equivalence and two-process isolation tests before any
  startup-performance credit.

This is the first real prepared-state serialization layer, not completion of
the V8-style heap snapshot or VJBlog startup path.

### VJ-ENG-B05-T01A-R1 follow-up — RequestFrame metadata lazy loading — 2026-08-30

- [x] Remove unconditional per-request parsing of path/query, forwarded
  protocol, host, client IP, and original URL from frame construction.
- [x] Load those metadata fields once at first field access and update the
  borrowed frame query view at that boundary; reset the load state when the
  owner-local frame context is recycled.
- [x] Preserve the existing hostname, IPv6, forwarded-IP, and default-HTTP
  semantics.
- [x] Verify with `zig build`, C++20 runtime (`7443/7443`), and VM
  (`167/167`) suites; formatter remains an independent lane and was not run.
- [ ] Route the complete maintained Express graph through a true fixed frame
  entry ABI; this change still leaves ordinary managed Request materialization
  and generic calls open.
- [ ] Establish controlled multi-round real-listener evidence before assigning
  throughput or latency credit.

This is a root-path reduction of eager request work, not completion of the
Node/libuv HTTP execution model.

### LLVM startup-hook mapping correction — 2026-08-30

- [x] Keep compiler-generated `__vj_*` lifecycle calls on the ordinary LLVM
  module-function path instead of applying the generic underscore builtin
  mapping.
- [x] Remove the false `vj__vj_prepare` runtime-symbol lookup for
  `__vj_prepare`, preserving `__vj_init` and `__vj_deserialize_main` in the
  same lifecycle boundary.
- [x] Verify `zig build`, `zig build test-vj-language-contract`, the native
  re-export contract, and the 275-test native pipeline; formatter was not run.
- [ ] Continue the actual prepared-image and deserialize-main performance
  work; this correction restores LLVM correctness but does not close startup
  or Node parity.

### VJ-ENG-B12-SNAPSHOT-T03 prepared-image CLI dispatch and initializer skip — 2026-08-30

- [x] Route `.vjimg` files from `vj run` into the linked-artifact runner;
  source parsing is no longer attempted for startup images.
- [x] Verify a real v2 prepared image on macOS arm64: the restored state
  produced `42`, the ordinary initializer side effect `source-main` was absent,
  and the trace order was `module.initialize.skipped` →
  `startup.state.restore` → `deserialize-main`.
- [x] Pass `zig build`; formatter remains outside this lane and was not run.
- [x] Add source/image primitive round-trip coverage through the startup-image
  contract gate; the gate rejects an empty state section.
- [ ] Add broader source/image equivalence and two-process isolation coverage.
- [ ] Measure alternating real VJBlog cold/warm source-vs-prepared listener
  rounds before assigning startup-performance credit.

This fixes the CLI entry-point root cause and closes the prepared restore order
for the primitive-state slice. It does not claim a complete V8 heap snapshot,
fast process startup for VJBlog, or Node parity.

### VJ-ENG-B05-T01A-R2 libhv event-loop readiness boundary — 2026-08-30

- [x] Remove the `onWorkerStart` callback from VJ's readiness contract. In this
  libhv integration it was queued before `EventLoop::run()` and was not a
  reliable lifecycle signal.
- [x] Keep `http_server_run(wait=0)` non-blocking: it binds the socket
  synchronously and starts the event-loop thread; listener readiness is the
  successful bind, while event-loop execution is an independent backend
  concern.
- [x] Verify with a rebuilt native listener probe, `zig build`, VM `167/167`,
  and `git diff --check` on macOS arm64.
- [ ] Remove the remaining first-request delay in the native integrated path
  through direct root-cause profiling; do not count this readiness fix as
  throughput credit.
- [ ] Run controlled multi-round Node/VJ raw-frame and VJBlog comparisons.

This closes the backend listener readiness contract only. It does not close the
libuv-equivalent event loop, native request hot path, or Node parity.

### VJ-ENG-B05-T01A-R3 native integrated deferred listen — 2026-08-30

- [x] Defer native integrated socket activation until the callback and route
  plan are installed, matching the application-wiring-before-listen lifecycle.
- [x] Keep the legacy VM listener path immediate and unchanged.
- [x] Pass the real `make check-native-http-middleware-plan` listener gate on
  macOS arm64.
- [x] Measure cold-start impact independently with the same two-round,
  50-request, concurrency-16 harness: after the fix, native Express readiness
  was `376 ms` then `26 ms`, and raw-frame readiness was `374 ms` then `29 ms`;
  the previous run was `10.6 s`/`27.8 ms` and `1.06 s`/`28.8 ms`.
- [ ] Continue executable-image/runtime initialization work for the remaining
  cold-process gap.

This closes the accept-before-dispatcher race only; it does not complete the
Node/libuv startup or runtime model.

### VJ-ENG-B05-T01A-R4 owner-loop API experiment — 2026-08-30

- [x] Test the Node-style owner-thread event-loop idea against libhv's
  blocking `http_server_run(wait=1)` path.
- [x] Reject and remove the direct blocking adaptation after real benchmark
  evidence: Express first-round readiness was about `953 ms`, raw-frame was
  about `10.46 s`, and shutdown ownership became coupled to callback
  registration.
- [ ] Design a non-blocking owner-loop backend ABI with explicit lifecycle
  operations: bind/start, owner-thread pump, and stop.
- [ ] Re-run cold-start, steady-state, and SIGTERM listener gates before
  making the owner-loop path the integrated default.

This is a negative experiment that narrows the root cause. It does not grant
Node parity or startup-performance credit. Formatter is independent and was
not run.

### VJ-ENG-B01-T03 cold-process versus steady-state evidence — 2026-08-30

- [x] Run three alternating rounds with the same Node/VJ HTTP harness, 50
  requests per round, and concurrency 16.
- [x] Record steady-state evidence: VJ Express native averaged `21,750 req/s`
  versus Node Express `6,117 req/s`; raw-frame VJ averaged `23,668 req/s`
  versus Node `12,155 req/s`.
- [x] Separate cold startup from runtime handler time: the pre-fix VJ native
  first-round readiness was `947.8 ms` for Express and `432.2 ms` for
  raw-frame, then `26–29 ms`; the post-fix run was `376 ms`/`374 ms`, then
  `26–29 ms`. Internal listener traces remained about `1.6–2.0 ms`, so the
  remaining cold cost is outside request handling and outside the bind call.
- [x] Keep formatter outside the benchmark lane; it was not run.
- [ ] Profile and remove the first-process executable/dyld/runtime startup
  cost; do not assign startup parity from warm rounds.
- [ ] Add prepared-image and persistent-runtime rounds for the real VJBlog
  application.

This closes the measurement ambiguity and selects cold-process startup as the
next root-cause owner. It does not claim overall Node superiority or startup
parity.

### VJ-ENG-B01-T04 real VJBlog cold/warm baseline — 2026-08-30

- [x] Run the product VJBlog API source lane with the existing real benchmark,
  10 requests, concurrency 2, and a cold isolated runtime.
- [x] Record source evidence: readiness `3789 ms`, VM execution `95.82 ms`,
  request p95 `1.16 ms`, and module-pack/IR preparation reported `6382.46 ms`.
- [x] Run the built native VJBlog API lane under the same request workload and
  confirm graceful exit: cold readiness `1132 ms`, RSS about `20 MB`, and
  request p95 `14.54 ms`.
- [x] Run a second native round: readiness `106 ms`, request p95 `14.35 ms`,
  and graceful exit without forced termination.
- [ ] Separate VJBlog database/business-path cost from transport cost and
  compare the same API workload with Node.
- [ ] Replace source cold module-pack reconstruction with a directly loadable
  prepared artifact/startup image.

This establishes product-level evidence: source startup is dominated by
rebuilding the module/IR graph, while native startup is lower but still has a
cold-process gap and slower real business handlers. Fixture throughput must
not be used as a VJBlog product claim. Formatter is independent and was not
run.

### VJ-ENG-B01-T05 real VJBlog boundary instrumentation — 2026-08-30

- [x] Confirm persistent source module-cache reuse with two processes: cold
  readiness `3783 ms`, warm readiness `104 ms`, source request p95 about
  `1.1 ms`, and throughput about `2490 req/s`.
- [x] Confirm the native route plan is active for real `/health` and
  `/api/posts` handlers and uses the frame ABI; frame preparation was about
  `0.01 ms`, middleware about `0.6–1.0 ms`, and route execution about
  `0.7–1.3 ms`.
- [x] Verify that the current `std.db` native implementation already uses a
  URL-keyed connection pool and cached prepared statements; do not duplicate
  that mechanism in VJBlog.
- [ ] Add request-scoped timings for database acquire, SQL execution, row
  materialization, VJ object allocation, JSON encoding, and response commit.
- [ ] Run the same API workload against an equivalent Node implementation and
  fix the largest measured native boundary at its owning layer.
- [ ] Repeat the comparison at concurrency `1`, `2`, `4`, `16`, and `64`
  with alternating order and graceful-shutdown verification.

This task replaces the unverified assumption that physical SQLite reconnects
are the dominant cause. It separates the compiler cold-start problem from the
native real-application request path. Formatter is outside this batch and
must not run.

### VJ-ENG-B01-T05A native VJBlog database-boundary profile — 2026-08-30

- [x] Add an opt-in `VJ_DB_PROFILE=1` profile with zero timing work when
  disabled; formatter remains outside the test lane.
- [x] Measure the real native VJBlog workload: 20 connection acquisitions
  took `0.797 ms`, 28 queries `0.561 ms`, 82 result advances `0.537 ms`, and
  string/integer extraction `0.044 ms` total.
- [x] Correlate with HTTP profile: native dispatch averaged `1.744 ms`, reply
  transport `0.021 ms`, while client p95 was `7.108 ms`.
- [ ] Instrument the remaining interval from response commit to client
  completion, including native logging and libhv event-loop handoff.
- [ ] Measure VJ object allocation and JSON encoding separately from handler
  dispatch, then fix the largest owning boundary.

This evidence rejects SQLite pooling as the primary native VJBlog bottleneck;
the next root-cause slice is response completion and runtime/object execution.

### VJ-ENG-B01-T05B native VJBlog startup/JSON boundary profile — 2026-08-30

- [x] Add an opt-in JSON profile and startup-trace capture to the real API
  benchmark without adding work when the profiles are disabled.
- [x] Measure listener readiness at `40.262 ms`, dispatcher readiness at
  `54.613 ms`, and health-complete readiness at `108.655 ms` for a native
  artifact run.
- [x] Prove the JSON path used the wrapper fast path for all 31 calls,
  performed zero object-to-yyjson conversions, and averaged `0.003378 ms`
  for JSON stringification.
- [x] Correlate native dispatch (`1.811 ms` average), reply transport
  (`0.020 ms` average), and client p95 (`6.881 ms`).
- [ ] Add an equivalent real Node VJBlog API workload; do not infer Node
  parity from the generic Express fixture.
- [ ] Instrument the remaining runtime dispatch and client-completion
  interval, then fix the largest owning boundary.

This slice rejects JSON tree materialization and the earlier isolated `1.13 s`
startup sample as primary explanations. The next work must compare equivalent
real applications and separate process startup, runtime dispatch, and socket
completion. Formatter is outside this batch and must not run.

### VJ-ENG-B01-T05C equivalent Node control and request nursery boundary — 2026-08-30

- [x] Add an isolated Node `http` + `node:sqlite` control server for the
  benchmark; it is not included in the VJBlog package.
- [x] Align its posts query with VJBlog's window-count SQL and use the same
  `/health`, `/api/posts`, and `/api/metadata` workload.
- [x] Measure Node at `4003 req/s`, p95 `0.395 ms`, versus VJ native at
  `215 req/s`, p95 `7.043 ms`.
- [x] Add the formal `VJBLOG_REQUEST_LOG` configuration switch and rerun the
  fair A/B; disabling logging reached `239 req/s`, p95 `6.135 ms`.
- [ ] Replace per-request boxed-value/object tracking and destruction with a
  request nursery whose fast path is bump/reset based, while preserving
  explicit promotion at async/stored escape boundaries.
- [ ] Add per-request nursery timing and allocation counts, then verify the
  change against the equivalent Node control at concurrency `1`, `4`, `16`,
  and `64`.

The evidence rejects compiler startup, SQLite, JSON conversion, and logging as
the primary explanation. The remaining work is a runtime ownership/allocator
change, not an application-specific shortcut. Formatter is outside this batch
and must not run.

### VJ-ENG-B01-T05D endpoint isolation and nursery falsification — 2026-08-30

- [x] Add `BENCHMARK_WORKLOAD_PATHS` to isolate one API endpoint without
  changing the application workload or enabling formatter.
- [x] Measure native versus equivalent Node on `/api/posts`: `386` versus
  `3669 req/s`, with native p95 `2.710 ms` versus Node `0.439 ms`.
- [x] Measure native endpoint floors: `/health` `490 req/s` / p95 `2.166 ms`;
  `/api/metadata` `119 req/s` / p95 `8.999 ms`.
- [x] Test request-local string reuse; it produced no material improvement,
  so string allocation is not accepted as the primary bottleneck.
- [ ] Replace the partial per-type reuse pools with a complete bump/reset
  request nursery for managed Request/Response values and temporary roots;
  retain explicit promotion for stored, returned, and async escapes.
- [ ] Add nursery phase timings and repeat the endpoint-isolated comparison at
  concurrency `1`, `4`, `16`, and `64` before assigning performance credit.

The current evidence explains why outer transport and compiler optimizations
have not closed the gap: the hot path still crosses the managed VJ value and
ownership model for every request. This remains an open runtime task, not a
VJBlog-specific response cache or compatibility shortcut. Formatter is outside
this batch and must not run.

### VJ-ENG-B01-T05E request nursery bulk-reset fast path — 2026-08-30

- [x] Track request-scope escape state from promotion and async retention.
- [x] Skip per-object root scans for no-escape requests while retaining exact
  promotion/root checks for escaping requests.
- [x] Verify native `/api/posts`: `386` to `1011 req/s`, p95 `2.710` to
  `1.103 ms`.
- [x] Verify mixed VJBlog workload: `239` to `582 req/s`, p95 `6.135` to
  `3.203 ms`; `/api/metadata`: `119` to `306 req/s`.
- [x] Confirm HTTP 200 responses and graceful process shutdown.
- [ ] Replace the remaining boxed Request/Response field and generic managed
  call boundaries with a fixed frame/direct-call representation.
- [ ] Repeat the Node control comparison at concurrency `1`, `4`, `16`, and
  `64`; no Node-parity credit is assigned from the single-client result.

This closes the measured request-scope teardown slice. It does not close the
runtime performance gate; the remaining gap is in the managed value/call graph
itself. Formatter is outside this batch and must not run.

### VJ-ENG-B01-T05F response sidecar ownership and startup split — 2026-08-30

- [x] Replace per-request `NativeIntegratedResponseContext` allocation with an
  owner-local pool; recycle only after lazy response destruction.
- [x] Build the runtime after the change with `zig build`.
- [x] Capture a real ReleaseFast startup trace: listener readiness about
  `40 ms`, cold source readiness `3756.7 ms`, module-pack compilation about
  `3013 ms`, and module-pack IR worker time about `6487 ms` aggregate.
- [ ] Measure sidecar-pool impact with a warmed, endpoint-isolated A/B run.
- [ ] Implement startup-image/module-pack loading that avoids cold source
  materialization; do not count module cache reuse as a startup-image result.
- [ ] Continue fixed Request/Response frame and direct managed-call work; the
  sidecar pool alone cannot close the Node control gap.

This task separates a small allocator win from the two primary architectural
gaps. Formatter is outside this batch and must not run.

### VJ-ENG-B01-T05G precompiled artifact startup proof — 2026-08-30

- [x] Rebuild the real VJBlog API and migration executables after the runtime
  sidecar change.
- [x] Start the API artifact with an isolated runtime root and verify `/health`
  reports `schema_ready:true`.
- [x] Confirm the artifact log contains no compiler or module-cache phase.
- [x] Confirm graceful shutdown after `SIGTERM`.
- [ ] Record a measured artifact cold-start time and compare it only with a
  Node executable startup path, not with the source runner.
- [ ] Replace remaining compile/materialize work in packaged startup with a
  validated prepared startup image and deserialize-main path.

This closes only the compiler-free artifact boundary. Formatter is outside
this batch and must not run.

### VJ-ENG-B01-T05H immutable server-state lookup — 2026-08-30

- [x] Cache integrated transport headers and logging policy in the long-lived
  listener owner context.
- [x] Remove per-request dynamic app-field reads and header string unboxing
  from the integrated callback.
- [x] Verify `zig build` after the change.
- [ ] Run a warmed endpoint-isolated A/B benchmark and record only measured
  improvement.
- [ ] Continue eliminating the remaining Request/Response managed boundary.

This task reduces repeated server-state lookup without changing request
semantics. Formatter is outside this batch and must not run.

### VJ-ENG-B01-T05I warmed native/Node endpoint comparison — 2026-08-30

- [x] Make the benchmark entry points enumerate concurrency `1`, `4`, `16`,
  and `64` by default; retain `BENCHMARK_CONCURRENCY` for a focused single
  point.
- [x] Document separate VJBlog control (`/health,/api/metadata`) and
  database/business (`/api/posts`) lanes for both the Node equivalent and the
  native artifact.
- [x] Smoke-test both isolated lanes at concurrency `1` and `4` for the Node
  equivalent and control lane for the native artifact; every request returned
  `200` and graceful shutdown passed.
- [ ] Run the full alternating ReleaseFast comparison at `1`, `4`, `16`, and
  `64`, with repeated cold and warm rounds, then record the results here.
- [ ] Repeat the full comparison after the ordinary handler fixed-frame entry
  is implemented; current smoke results are harness validation only and do
  not grant a performance claim.

The matrix is now executable and separates startup, transport/control, and
database/business evidence. The full product comparison remains open until
the longer alternating run and the managed Request/Response boundary work are
complete. Formatter is independent and was not run.

### VJ-ENG-B01-T05L ReleaseFast endpoint evidence and real-handler boundary — 2026-08-30

- [x] Complete the current two-round ReleaseFast endpoint matrix at
  concurrency `1`, `4`, `16`, and `64` for the isolated control and
  database/business lanes. Both runtimes returned `200/200` for every sample
  and every process exited without forced shutdown.
- [x] Record database/business evidence: Node measured
  `3988/4545 req/s` at concurrency 1 (cold/warm), `7748–8150 req/s` at 4,
  `6731–7292 req/s` at 16, and `5853–6469 req/s` at 64. VJ native measured
  `1145/1247 req/s` at 1, `1383–1413 req/s` at 4, `1349–1373 req/s` at 16,
  and `1337–1370 req/s` at 64. This is evidence of a remaining managed
  business-path gap, not a startup or SQLite-connectivity failure.
- [x] Record control-lane evidence: Node measured
  `4586/5542 req/s` at concurrency 1 and `6611–10308 req/s` across 4/16/64;
  VJ native measured `560/575 req/s` at 1 and `578–595 req/s` across 4/16/64.
  The VJ control lane's flat scaling and p95 growth identify listener-thread
  execution and managed request dispatch as an active bottleneck.
- [x] Run the real native VJBlog route-plan trace for `/api/posts`: the route
  plan reported `frame=0`, followed by typed Request allocation and the
  aggregate handler call. This directly proves that the ordinary VJBlog
  handler fixed-frame entry is not implemented yet; the synthetic sidecar
  fixture's frame path must not be counted as product coverage.
- [x] Run the opt-in DB and HTTP profiles on the same native process. The
  eight-request posts sample reported 10 DB connects, 12 queries, and 20
  result advances, while HTTP dispatch averaged `0.815 ms` and reply
  transport `0.019 ms`. The remaining cost is therefore in the VJ managed
  handler/value path and synchronous listener execution, not socket reply
  writing alone.
- [ ] Implement source-compatible ordinary-handler lowering for real handler
  call graphs, including a deoptimization boundary for unsupported branches;
  do not mark a route frame-eligible based on a synthetic or partial sidecar.
- [ ] Move real database work off the listener loop and resume the owning
  request through Promise/event-loop state; the current `poolResult` helper is
  not an implementation of asynchronous DB execution.
- [ ] Repeat the full comparison in alternating runtime order after those two
  owning-layer changes. Formatter remains independent and must not run.

This checkpoint corrects the optimization hypothesis: transport and route-plan
work is already below the dominant interval, while the real product route is
still aggregate and synchronous. No Node-parity claim is assigned.

### VJ-ENG-B01-T05K direct summary materialization — 2026-08-30

- [x] Add a dedicated public-summary repository result so `/api/posts` does
  not materialize a full post row and then project it a second time.
- [x] Align the Node control to the same 13-column summary query shape.
- [x] Verify build and HTTP correctness: VJ native returned `100/100` HTTP
  200 responses and shut down gracefully.
- [x] Measure the effect at concurrency `1`: VJ native improved from
  `1036` to `1089 req/s`, with p95 improving from `1.172` to `1.100 ms`.
- [ ] Continue with generic managed Request/Response frame and lifetime
  optimization; this application-level projection removal is only one slice.

The result confirms that intermediate object materialization is a real cost,
but the remaining gap is still owned by the managed execution path. Formatter
is outside this batch and was not run.

### VJ-ENG-B01-T05L compiler-owned static JSON object ABI — 2026-08-30

- [x] Add separate compiler/VM/native contracts for static object literal
  construction and primitive field stores.
- [x] Keep generic JSON setter semantics unchanged for clone, decode, and
  dynamic object paths.
- [x] Run the native pipeline contract: `130 total, 260 passed, 0 failed`.
- [x] Run the real isolated VJBlog endpoint control: native `1095 req/s`,
  p95 `1.063 ms`; Node equivalent `3594 req/s`, p95 `0.473 ms`; 30/30 HTTP
  200 responses for each lane and graceful shutdown.
- [ ] Continue with the owning managed Request/Response call graph and
  request-scope allocation path; this ABI slice does not close Node parity.

The 100-request attempt hit the application's 429 limit and is excluded from
the evidence. Formatter is outside this batch and was not run.

- [x] Run 30 successful `/api/posts` requests at concurrency `1` against the
  rebuilt native artifact.
- [x] Record native warm result: `1011 req/s`, p95 `1.118 ms`, readiness
  about `104 ms`.
- [x] Run the same workload against the Node equivalent control.
- [x] Record Node warm result: `4355 req/s`, p95 `0.344 ms`, readiness about
  `105 ms`.
- [ ] Repeat at concurrency `4`, `16`, and `64`.
- [ ] Replace the remaining managed Request/Response materialization and
  generic call path; allocator and server-state pools are not sufficient.

This comparison proves that the current gap is steady-state execution rather
than process readiness. Formatter is outside this batch and must not run.

### VJ-ENG-B01-T05N immutable response-header view — 2026-08-30

- [x] Keep listener-level default and admin headers immutable and borrow them
  through the synchronous response owner instead of copying the full default
  header block into every request.
- [x] Reserve the final response header buffer once using the borrowed header
  sizes, then append route-specific headers.
- [x] Pass `git diff --check`, `zig build`, and the VJBlog split-TU native
  executable gate.
- [ ] Run a warmed endpoint-isolated A/B benchmark before assigning any
  throughput or latency credit.

This removes one request-level native string copy/allocation boundary. It is a
runtime hot-path correction, not Node parity evidence; the remaining managed
Request/Response materialization and generic call path remain open. Formatter
is outside this batch and must not run.

### VJ-ENG-B01-T05M process configuration cache-hit boundary — 2026-08-30

- [x] Move the `configForRuntime` cache check ahead of package/root
  environment reads and path normalization.
- [x] Preserve environment-generation invalidation and explicit runtime-root
  changes.
- [x] Pass `zig build`; the follow-up module-pack run reused `55/55` module
  caches.
- [ ] Measure an alternating identical VJBlog/Node listener A/B before
  assigning throughput credit.
- [ ] Continue the generic typed Request/Response region and direct-call
  lowering; this configuration boundary is only a small steady-state slice.

Formatter remains an independent lane and was not run.

#### P3-01 propagation checkpoint — 2026-08-31

The propagation contract is recorded in
[`vj-runtime-option-result-propagation-contract-2026-08-31.md`](../../design/vj-runtime-option-result-propagation-contract-2026-08-31.md).
Propagation is explicit typed control flow: a `match` over a concrete
`Option`/`Result` returns the corresponding canonical variant from each arm,
and the enclosing return type fixes generic payload types before each arm is
validated. No hidden `?` operator, helper-call fallback, or second error
representation is introduced. The positive propagation fixture passed through
the refreshed VM with both `Ok` and `Err` paths; its invalid payload fixture
failed semantic analysis. The filtered native pipeline passed the propagation
positive and negative rows. This closes the propagation portion of the
P3-01 definition slice; ignored-result diagnostics, boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem close Result boundary checkpoint - 2026-08-31

The filesystem close contract is recorded in
[`vj-runtime-option-result-filesystem-close-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-close-contract-2026-08-31.md).
`std.fs.closeResult` returns canonical `Result<bool, object>`: open file or
directory handles and already-closed handles return `Result::Ok(true)`, while
non-handles preserve `fs/close/invalidHandle` as `Result::Err(error)`. The
checked VM/native paths close directly under their owning handle models and do
not infer a structured error from the legacy boolean result. The real file and
directory close/idempotence cases and invalid-handle case passed through
source-backed VM and separately built native executable lanes; a native
deadlock found during this verification was fixed by releasing the handle
mutex before constructing the error payload. This closes only the filesystem
close Result cell; remaining resource boundary migration, cancellation/fatal-
error expansion, and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem writeChunk Result boundary checkpoint - 2026-08-31

The filesystem writeChunk contract is recorded in
[`vj-runtime-option-result-filesystem-write-chunk-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-write-chunk-contract-2026-08-31.md).
`std.fs.writeChunkResult` now returns canonical `Result<int, object>`:
successful writes preserve the exact byte count, including `Result::Ok(0)`
for empty content. Invalid, closed, and wrong-kind handles preserve the
structured `fs/writeChunk/invalidHandle` error as `Result::Err(error)`. The
checked VM/native paths write directly under their owning handle models and do
not reuse the legacy `-1` sentinel. The real temporary-file payload and
empty-write cases, plus the invalid-handle negative case, passed through
source-backed VM and separately built native executable lanes. This closes only
the filesystem writeChunk Result cell; remaining resource boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem flush Result boundary checkpoint - 2026-08-31

The filesystem flush contract is recorded in
[`vj-runtime-option-result-filesystem-flush-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-flush-contract-2026-08-31.md).
`std.fs.flushResult` now returns canonical `Result<bool, object>` for a valid
open file, while non-handles and closed handles preserve the structured
`fs/flush/invalidHandle` error as `Result::Err(error)`. The checked VM/native
paths flush directly under their owning file-handle models, and native error
construction occurs after releasing the handle mutex. The real temporary-file
write/flush/readback case and invalid-handle cases passed through source-backed
VM and separately built native executable lanes. This closes only the
filesystem flush Result cell; remaining resource boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem seek Result boundary checkpoint - 2026-08-31

The filesystem seek contract is recorded in
[`vj-runtime-option-result-filesystem-seek-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-seek-contract-2026-08-31.md).
`std.fs.seekResult` now returns canonical `Result<bool, object>` for successful
positioning from `set`, `cur`, or `end`. Non-handles preserve
`fs/seek/invalidHandle`, while unsupported origins preserve
`fs/seek/invalidArgument` as `Result::Err(error)`. The checked VM/native paths
parse and seek directly through their owning file-handle models, and native
error construction occurs after releasing the handle mutex. The real
temporary-file reposition/readback case and negative cases passed through
source-backed VM and separately built native executable lanes. This closes only
the filesystem seek Result cell; remaining resource boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem tell Result boundary checkpoint - 2026-08-31

The filesystem tell contract is recorded in
[`vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md).
`std.fs.tellResult` now returns canonical `Result<int, object>` for a valid
open file and preserves the exact current byte offset. Non-handles and closed
handles preserve `fs/tell/invalidHandle` as `Result::Err(error)`. The checked
VM/native paths query offsets directly through their owning file-handle models,
and native error construction occurs after releasing the handle mutex. The
real temporary-file offset case and negative cases passed through source-backed
VM and separately built native executable lanes. This closes only the
filesystem tell Result cell; remaining resource boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem eof Result boundary checkpoint - 2026-08-31

The filesystem EOF contract is recorded in
[`vj-runtime-option-result-filesystem-eof-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-eof-contract-2026-08-31.md).
`std.fs.eofResult` now returns canonical `Result<bool, object>` for valid
open file handles, preserving `Ok(false)` before EOF and `Ok(true)` after the
stream reaches EOF. Non-handles and closed handles preserve
`fs/eof/invalidHandle` as `Result::Err(error)`. The checked VM/native paths
query EOF directly under their owning file-handle models, with native error
construction after releasing the handle mutex. The real temporary-file EOF
transition and invalid-handle cases passed through source-backed VM and
separately built native executable lanes. This closes only the filesystem
eof Result cell; remaining resource boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open.

#### P3-01 filesystem isOpen Result boundary checkpoint - 2026-08-31

The filesystem handle-state contract is recorded in
[`vj-runtime-option-result-filesystem-is-open-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-open-contract-2026-08-31.md).
`std.fs.isOpenResult` now returns canonical `Result<bool, object>` for both
file and directory handles: an open handle is `Ok(true)`, while a known
explicitly closed handle is `Ok(false)`. Non-handles preserve
`fs/isOpen/invalidHandle` as `Result::Err(error)`. The checked VM/native paths
query their owning handle models directly, and native invalid-handle error
construction occurs after releasing the handle mutex. Real temporary-file and
temporary-directory lifecycle cases plus non-handle negatives passed through
source-backed VM and separately built native executable lanes. This closes
only the filesystem isOpen Result cell; remaining resource boundary
migration, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open.

#### P3-01 filesystem isFileHandle Result boundary checkpoint - 2026-08-31

The filesystem handle-kind contract is recorded in
[`vj-runtime-option-result-filesystem-is-file-handle-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-file-handle-contract-2026-08-31.md).
`std.fs.isFileHandleResult` now returns canonical `Result<bool, object>`:
file handles, including known closed file handles, return `Ok(true)`;
directory handles return `Ok(false)`; and non-handles preserve
`fs/isFileHandle/invalidHandle` as `Result::Err(error)`. The checked VM/native
paths query their owning handle kinds directly, and native invalid-handle
error construction occurs after releasing the handle mutex. Real temporary
file/directory lifecycle cases, closed-handle kind retention, and non-handle
negatives passed through source-backed VM and separately built native
executable lanes. This closes only the filesystem isFileHandle Result cell;
remaining resource boundary migration, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.

#### P3-01 filesystem isDirHandle Result boundary checkpoint - 2026-08-31

The filesystem handle-kind contract is recorded in
[`vj-runtime-option-result-filesystem-is-dir-handle-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-dir-handle-contract-2026-08-31.md).
`std.fs.isDirHandleResult` now returns canonical `Result<bool, object>`:
directory handles, including known closed directory handles, return `Ok(true)`;
file handles return `Ok(false)`; and non-handles preserve
`fs/isDirHandle/invalidHandle` as `Result::Err(error)`. The checked VM/native
paths query their owning handle kinds directly, and native invalid-handle
error construction occurs after releasing the handle mutex. Real temporary
file/directory lifecycle cases, closed-handle kind retention, and non-handle
negatives passed through source-backed VM and separately built native
executable lanes. This closes only the filesystem isDirHandle Result cell;
remaining resource boundary migration, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.

#### P3-01 cancellation and fatal-error evidence checkpoint - 2026-08-31

The cancellation and fatal-error contract is recorded in
[`vj-runtime-option-result-cancellation-fatal-contract-2026-08-31.md`](../../design/vj-runtime-option-result-cancellation-fatal-contract-2026-08-31.md).
The canonical outcome matrix now has an explicit source-backed fixture:
successful operations remain `Result::Ok`, absent values remain
`Option::None`, retryable outcomes remain `Result::Err`, thrown fatal values
remain rejected Promises, and cancellation remains the terminal Future state.
The focused checker passed the aggregate positive fixture in the VM and in a
separately built native executable. It also rejected the invalid concrete
`Result<int,string>` constructor in both VM and native compilation lanes.
This closes only the P3-01 cancellation/fatal-error evidence slice; broader
P3-01 aggregation and later runtime ownership, event-loop, and release gates
remain open.

#### P3-01 aggregate evidence gate checkpoint - 2026-08-31

The P3-01 aggregate evidence gate is closed for the currently maintained
Option/Result surface. The focused VM/native boundary checkers passed the
filesystem and network Result slices, process-channel Option behavior, the
canonical representation, construction/matching, serialization, propagation,
ignored-result, async, and database value fixtures. The cancellation/fatal
checker additionally passed success, absent, retryable, rejected-Promise, and
cancelled-Future rows plus the invalid concrete Result negative row. The
complete fresh-cache `zig build test` run remains independently non-green only
in three pre-existing W15 midend integration assertions outside this P3-01
surface; those failures are recorded as a separate regression and are not
used to weaken this gate. This closes P3-01; P3-02 resource ownership remains
the next task in order.

### Stage12.108 P3-03 split-worker source hydration - 2026-08-31
- [x] Split module-cache workers hydrate interface-only modules through private mutable loader/cache ownership while keeping the shared semantic graph read-only.
- Evidence: `src/main.cpp`; current ReleaseFast source-backed VJBlog migration rebuilt 31 modules from a clean run-cache and completed successfully, the module-loader negative/edge suite passed `60/60` plus `35/35`, and the real VJBlog native and VM/source `/api/posts` lanes each returned four HTTP 200 responses with clean shutdown. The source lane rebuilt all 84 modules through the worker path without disabling run-cache.
- Root cause: `run_compile_module_worker` passed a read-only loader view into `run_compile_single_module_bytecode`, whose interface-only native-tier hydration called the mutation-only `module_loader_reload`; the target was also incorrectly passed the CLI entry as an import caller, triggering the self-import guard in an isolated loader. The worker now owns an isolated mutable loader/cache for hydration, and the canonical target load is a root request with no caller path.
- Scope: this closes only the split-worker hydration correction needed for P3-03 evidence collection. The real VJBlog middleware, error, async, abort, request-scope, and aggregate evidence rows remain open.

### Stage12.109 P3-03 VJBlog middleware native parity - 2026-08-31
- [x] Real VJBlog middleware behavior is preserved by the native route plan for request IDs, security/cache headers, configured-origin preflight, and disallowed-origin rejection.
- Evidence: `src/runtime/vj_native_net.cpp`, `tests/unit/test_cpp20_runtime.cpp`, `vjblog/src/api/transport.vj`, and the real VJBlog listener lanes. The source-backed VM listener, after a formal migration on a clean temporary runtime, observed `/health` 200 with request ID and `X-Content-Type-Options`, `/api/posts` 200 with request ID and `Cache-Control: no-store`, configured-origin `OPTIONS /api/posts` 204 with the exact origin and allowed methods, and a disallowed origin 403 with `origin_not_allowed`. The separately rebuilt native listener passed the same four checks (`4/4`) on the same provisioned runtime; its route-plan trace shows `app middleware ... managed=1` before both planned routes and the disallowed request terminates at 403. Fresh-isolated `zig build test-cpp20-runtime --cache-dir /tmp/vj-cpp-runtime-p303` passed `7870/7870`; `npm --prefix vjblog run build:api` rebuilt the native API and migration executables.
- Root cause: the integrated listener read `App` fields 6/7 (`settings`/`locals`) instead of the cached header fields 8/9, so native commits omitted app transport headers. Separately, a planned route with managed aggregate middleware entered the direct-handler branch and bypassed the app guard; the callback now enters the owner-local frame path whenever app/route managed middleware is present, executes that middleware, and only then invokes the planned handler. No compatibility shim or alternate policy was added.
- Scope: this closes only the P3-03 real VJBlog middleware row. The P3-03 aggregate evidence gate remains open for error, async, abort, request-scope escape, and complete VM/native aggregate coverage.

### Stage12.111 P3-03 real VJBlog async route evidence - 2026-09-01

- [x] Real VJBlog async handler success and rejection behavior is proven on
  both VM/source and native listener lanes.
- Evidence: `vjblog/tests/integration/testAsyncRouteHttpServer.vj` reuses
  `buildBlogApiApplication`, its real middleware/error stack, and the VJBlog
  transport response helpers. `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh`
  performed a fresh migration and isolated VM/native listener runs. Both
  lanes returned HTTP 200 with the expected JSON `route`/`path` body after a
  timer-backed `await`, and HTTP 500 with
  `ROUTE_HANDLER_RUNTIME_ERROR` for rejected async handler execution. The
  existing `asyncRouteHandlerContractInvalid` negative also passed in both
  `build` and `run` lanes, preserving rejection of the synchronous
  `RouteHandler` contract.
- Root cause: the VM owner loop only advanced libuv after a request event; an
  idle poll returned no event and left the timer-backed parked continuation
  without another owner checkpoint. `src/vm/vm_stdlib_net.cpp` now advances
  libuv, owner microtasks, VM tasks, and the following microtask checkpoint
  before leaving an empty poll batch. This fixes the owner loop directly; no
  synchronous wait, compatibility shim, or alternate response path was
  added.
- Scope: this closes the real VJBlog async success/rejection row. Abort,
  request-scope escape, and the complete P3-03 VM/native aggregate gate
  remain open.

### Stage12.112 P3-03 owning two-argument value dispatch - 2026-08-31
- [x] Provide an owning two-argument dispatch primitive that returns the
  callable result as a VJ `any` value for the future async continuation owner.
- Evidence: `stdlib/std/dispatch.vj` exposes `call2Value`, backed by the
  `_call_fn2_value` semantic contract, VM registration, LLVM `RET_ANY` ABI
  mapping, and native result reboxing in `native_call_value_impl`. The fresh
  ReleaseFast artifact passed `tests/express/dispatchCall2Value.vj` through VM
  run and native build plus execution; `zig build test-cpp20-runtime` passed
  `8000/8000`; the async route negative contract passed in both lanes.
- Root cause: the existing native closure value call returns a typed callable's
  raw ABI word, while an owning `any` caller needs the callable signature to
  rebox that result. The new boundary performs that conversion at the owning
  call site and keeps the existing typed direct-dispatch ABI unchanged.
- Scope: this closes only the call-result prerequisite. It does not admit async
  route handlers, retain request/transport ownership across Promise settlement,
  or close the P3-03 aggregate evidence gate; the Stage12.111 blocker remains
  the next open slice.

### Stage12.113 P3-03 async route registration ownership split - 2026-08-31
- [x] Register Promise-returning handlers in a dedicated async route table and
  prevent the synchronous native route plan from claiming them.
- Evidence: `stdlib/express/app.vj`, `stdlib/express/appRoutes.vj`,
  `stdlib/express/mod.vj`, `stdlib/express/routerCore.vj`,
  `stdlib/express/routerRegisterCore.vj`, `stdlib/express/router.vj`, and
  `src/runtime/vj_native_net.cpp` now carry `AsyncRouteHandler`, `asyncIndex`,
  and explicit native-plan exclusion. `tests/express/asyncRouteRegistration.vj`
  passed VM run and native build plus execution on the fresh ReleaseFast
  artifact; the existing sync-API async negative passed in both lanes.
- Root cause: a Promise-returning callable cannot share the synchronous
  `RouteHandler` direct table or frame/sink route-plan claim. The route record
  now preserves the async owner explicitly, including mounted-router offsets,
  while the sync plan skips it until continuation ownership is implemented.
- Scope: this closes only registration ownership separation. It does not claim
  async dispatch, request/transport retention, Promise settlement, abort, or
  the P3-03 aggregate evidence gate.

### Stage12.115 P3-03 VJBlog client-abort transport ownership - 2026-09-01
- [x] A real client disconnect removes the connection-owned HTTP writer/context, drops an already-batched request before owner dispatch, and rejects a late async response commit on both VM/source and native listener lanes.
- Evidence: `src/vm/net_backend_libhv.cpp`, `src/runtime/vj_native_net.cpp`, `vjblog/tests/integration/testAsyncRouteHttpServer.vj`, and `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh`; the checker performed a fresh migration, successful timer-backed async response, rejected async response, a raw socket client abort against `/api/runtime/async-abort`, and a subsequent `/health` request. Both lanes observed `VJBLOG_ASYNC_ABORT_LATE_COMMIT=false`, remained alive, and returned health 200. The fresh C++20 runtime suite passed `8013/8013`; the async contract and dispatch checkers also passed.
- Root cause: the libhv receive callback previously invoked the registered native owner synchronously, preventing libhv from processing the peer close while an async route was awaiting; its close path also left writer/context entries addressable and the reply path reported success after `HttpResponseWriter::End()` rejected a disconnected channel. The backend now queues owner callbacks through the native owner poll loop, records close ids under the server mutex, removes all connection-owned state, skips aborted queued/batched requests, and requires a connected writer plus a successful terminal `End()` before reporting a commit.
- Scope: this closes only the P3-03 client-abort transport-ownership row. It does not close request-scope aggregate evidence or the complete P3-03 aggregate gate; no synchronous wait, compatibility shim, or alternate response path was added.

### Stage12.116 P3-03 real VJBlog request-scope escape evidence - 2026-09-01

- [x] Prove request-scope cleanup and explicit promotion on the real VJBlog application through both VM/source and separately built native listener lanes.
- Evidence: `vjblog/tests/integration/testRequestScopeHttpServer.vj` uses the real `buildBlogApiApplication` middleware/error stack and adds source-backed local, retained-object, and retained-array routes. `scripts/checks/product/vjblog/check_vjblog_request_scope_http.sh` performed a fresh migration and isolated VM/native runs; both lanes returned `/api/posts` 200, the local non-escaping JSON response, the retained object and array after intervening requests, and the unknown-route 404 `not_found` negative. Native profile telemetry asserted non-escaping object cleanup plus boxed promotion and array escape.
- Root cause of the evidence gap: the earlier request-scope product checker exercised only a standalone native app, so it did not prove the same ownership boundary through VJBlog's real middleware, error, and `/api/posts` application path. The new fixture/checker closes that product evidence row without changing the runtime ownership mechanism or adding a compatibility path.
- Scope: this closes only the P3-03 real VJBlog request-scope escape row. The complete P3-03 aggregate evidence gate remains open until its combined evidence is re-run and recorded.

### Stage12.117 P3-03 aggregate VM/native VJBlog evidence gate - 2026-09-01

- [x] Close the P3-03 real-application evidence gate across `/api/posts`, middleware, error, async, abort, and request-scope escape behavior.
- Evidence: `scripts/checks/product/vjblog/check_vjblog_request_scope_http.sh` passed with the current ReleaseFast artifact after fresh migration on both VM/source and separately built native listener lanes: `/api/posts` returned 200 with request-id, security, and no-store headers; configured-origin preflight returned 204; local request-scope cleanup, retained object/array values across later requests, and unknown-route 404 `not_found` all passed. `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh` passed fresh VM/native lanes for timer-backed async 200 success, 500 rejection with `ROUTE_HANDLER_RUNTIME_ERROR`, raw-socket abort with `VJBLOG_ASYNC_ABORT_LATE_COMMIT=false`, and subsequent `/health` 200. Native request-scope profile telemetry asserted cleanup, boxed promotion, and array escape. `zig build test-cpp20-runtime --cache-dir /tmp/vj-runtime-p303-aggregate --global-cache-dir /Users/linkworld01/.cache/zig` passed `8017/8017`.
- Root cause boundary: the aggregate was intentionally left open until real VJBlog listener evidence covered every required lifecycle row; synthetic frame/sidecar tests and isolated native request fixtures were not counted as product closure. The gate now closes from the real VM/native observations without adding a compatibility shim or alternate handler path.
- Scope: this closes P3-03 Borrowed Request/Response views. P3-04 is the next ordered Runtime Superset task.

### Stage12.114 P3-03 async owner continuation dispatch - 2026-09-01

- [x] Promise-returning route handlers settle through the owner continuation on
  both VM/source and native listener lanes, with success commit and rejection
  error handling covered by positive and negative evidence.
- Evidence: `stdlib/express/appServer.vj` admits only the dedicated async route
  table, dispatches the handler through owning `dispatch.call2Value`, attaches
  Promise fulfillment/rejection reactions, and routes rejection through the
  existing error middleware and single-commit path. `src/vm/vm_stdlib_net.cpp`
  pumps the owner task source and VM microtasks in the same request turn;
  `src/vm/net_backend_libhv.cpp` retains the direct callback writer/context in
  connection-owned tables; `src/runtime/vj_native_net.cpp` commits settled
  responses by server/connection identity before releasing the callback owner.
  The native capture root was fixed in `include/vj/ir.hpp`,
  `src/codegen/lambda_opt.cpp`, and `src/codegen/llvm_backend.cpp`: closure
  capture storage is explicitly materialized as a native fixed array and
  string captures are boxed before storage. `tests/express/asyncRouteDispatchServer.vj`
  and `scripts/checks/runtime/check_vj_runtime_http_async_route_dispatch.sh`
  passed `/async` 200 `ASYNC_OK` and `/reject` 500 with
  `ROUTE_HANDLER_RUNTIME_ERROR` on both VM/source and native lanes, using a
  fresh ReleaseFast artifact and isolated run cache. The async route contract
  negative also passed in both lanes, and fresh-cache
  `zig build test-cpp20-runtime` passed `8078/8078`.
- Root cause: the first async owner implementation lost non-terminal closure
  captures because ordinary VJ array allocas are opaque runtime handles rather
  than fixed native storage; settled native continuations therefore observed
  invalid callable state. The owning codegen path now marks and lowers this
  capture buffer with its actual IR array shape, while the ordinary VJ array ABI
  remains unchanged. The request owner and transport writer are retained at
  their existing owner registries until Promise settlement; no synchronous
  wait, compatibility shim, or alternate route implementation was added.
- Scope: this closes the generic async owner-continuation dispatch slice only.
  Stage12.111 remains open because the exact real VJBlog async success/rejection
  listener evidence, abort behavior, request-scope aggregate row, and complete
  P3-03 VM/native aggregate gate are still outstanding.
