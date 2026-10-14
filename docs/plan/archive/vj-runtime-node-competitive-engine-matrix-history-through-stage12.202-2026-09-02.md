# VJ Runtime and Express Competitiveness Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Historical archive through Stage12.202. This file preserves detailed
> measurements but is not the current matrix authority. Use
> `../vj-runtime-node-competitive-engine-matrix-2026-08-26.md` for status.

**Status:** In progress — baseline and engine separation are not yet closed
**Objective:** Make VJ applications start and serve HTTP workloads at least as
  well as Node.js and Express on a controlled benchmark, then exceed the Node
  baseline on explicitly measured axes.

This is a performance and runtime-engineering plan. It does not replace the
language foundation, native workflow, C++20 migration, or VJBlog SSR-removal
authorities. It owns the runtime/application-start path and the VJ Express
product path.

## 1. Current engine inventory

| Layer | Current implementation | Role | Current gap |
|---|---|---|---|
| Host runtime | C++20 `bin/vj` | Process, VM, native ABI, GC, CLI | One binary serves as compiler driver and application runner |
| Source compiler | Lexer/parser, semantic analyzer, IR, bytecode emitter | Converts VJ source into executable representations | Source compilation is still on the `vj run` startup path |
| Bytecode engine | VJ VM/interpreter with authenticated entry/dependency split images | Executes VJ bytecode and dependency initializers without startup relinking | Application entry source still compiles on its first development run; production entry delivery remains M18/M25 |
| Native engine | LLVM/native codegen, opt-in in-process callable tier, and native linker | Explicit AOT object/executable build path plus a tested in-process callable function with contract-derived external-symbol registration; `VJ_VM_NATIVE_TIER=1` can promote eligible source-run functions after the measured threshold | Parameterized promotion now covers fixed arities 0–6 with signature metadata and scalar/aggregate return categories, but Express Request/Response promotion remains open because the hot path still crosses managed aggregate and generic-call boundaries; retained cross-module graph linking, cold-start cost, and release policy remain open |
| Module engine | Persistent per-module cache, installed semantic image, and stdlib/VJ Express aggregate image | Reuses unchanged application modules and ships the dependency closure as a deployment artifact | Release macOS ARM64 `vj-server` now embeds the application runtime in single-file mode; VM stdlib registration uses capability masks, and linked VM loading lazily materializes unqualified private helpers while preserving exported/qualified/initializer bindings. Runtime-state snapshotting and capability-specific application-entry packaging remain open |
| HTTP transport | C++ libhv backend through `std.net` | Socket, HTTP parsing, polling, response writing | Needs direct Node/libuv-equivalent throughput and tail-latency proof |
| Express framework | VJ modules under `stdlib/express/` | App, router, middleware, request/response, server lifecycle | Framework dispatch and dynamic calls need profiling and specialization |
| VJBlog | `vjblog/api.vj` plus React/Vite client | Reference separated product | `make vjblog-dev-full` now auto-selects a manifest-backed native API when present; `VJBLOG_RUNTIME_MODE=vm` preserves explicit source/VM development; application snapshot restore and equivalent Node VJBlog baseline remain open |

## 1A. Node reference mechanisms audited

The comparison target is not a claim that every Node application is already
precompiled. Ordinary Node startup still loads the entry module and lets V8
produce executable representations; Node also provides optional persistent
compile cache, startup snapshots, and single-executable application paths.
Those mechanisms must be compared with the corresponding VJ mode explicitly.

| Node mechanism | Reference implication for VJ | Matrix coverage |
|---|---|---|
| V8 Ignition, Sparkplug, Maglev, and TurboFan tiers | Separate cold interpreter startup from hot-code optimization; measure tier-up cost and steady-state benefit | M08-M09 |
| CommonJS/ESM module loading and module/compile cache | Cache identity must be content/toolchain based, with safe invalidation and no accidental timestamp churn | M05-M07 |
| Event loop plus worker pool | Define non-blocking I/O, callback scheduling, fairness, cancellation, backpressure, and CPU-work offload; do not benchmark only socket throughput | M11, M21-M23 |
| Node HTTP streaming and connection lifecycle | Test streaming bodies, chunked transfer, keep-alive, aborts, timeouts, limits, and response backpressure without buffering whole messages | M11-M12, M24 |
| SEA, V8 code cache, and startup snapshot | Define whether VJ ships a bytecode/native artifact, an embedded asset bundle, serialized runtime state, or all three; record same-target invalidation limits | M04-M05, M18, M25 |
| Express middleware and routing contract | Verify order, `next`, error middleware, mounted routers, async/Promise rejection, request/response semantics, and maintained ecosystem scope | M13-M16, M27 |
| Node diagnostics and profiling APIs | Measure event-loop lag, CPU, allocations, GC pauses, startup phases, and tail latency with stable machine-readable evidence | M10, M19, M26 |

## 2. Baseline evidence and limits

The current user-observed cold path is:

| Phase | Observed value | Source of evidence |
|---|---:|---|
| Native stdlib build | about 7 seconds | `make vjblog-dev-full` terminal trace |
| VJ API module graph | about 59 seconds for 81 modules | `Initial module graph ready (rebuilt=81)` |
| Entry relink | about 3 seconds | `Entry relink complete` |
| Listener | starts only after compilation | `Listening on http://localhost:3101` |
| Warm cached direct run | about 2.3 seconds in the current checkout | `Phase 1: Reusing cached bytecode` measurement |

### Stage12.2 persisted import graph — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_import_edges.py` fixture
observed five canonical `edge` records and five exact `rdep` records in the
run-cache manifest. It rejected a transitive entry-to-leaf edge and executed
the same diamond graph successfully through VM and native lanes. This is
bounded evidence for persisted direct/reverse graph data only; source/API
fingerprints, closure rebuild, and full invalidation remain separate tasks.

### Stage12.2 source/API fingerprints — 2026-08-31

The source fingerprint gate preserves all five module keys on a warm run and
changes only the edited leaf after a content edit. The exported-API gate keeps
the fingerprint stable for implementation-only edits and changes only the
edited module after an exported signature edit. Both focused VM gates pass;
the native graph execution and parity boundary is covered by the adjacent
persisted import-graph gate. Closure rebuild and complete invalidation remain
open.

### Stage12.2 leaf dirty closure — 2026-08-31

The real leaf-closure gate rebuilt exactly the edited local module (`rebuilt=1`)
and reused the four clean local module artifacts without changing their
mtimes; the linked artifact remained valid. The fixture completed with VM `0`
and native `0`. This is bounded evidence for leaf implementation edits only;
exported-API closure widening and full invalidation remain open.

### Stage12.2 exported-API dirty closure — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_api_dirty_closure.py` gate
changed only `apiDirtyLeaf.vj`, detected one exported-API fingerprint change,
and recursively walked the persisted `rdep` graph. It rebuilt exactly five
affected local modules (`dirty_closure_size=5`, `rebuilt_modules=5`), retained
the two unrelated local module artifacts, and reported aggregate
`reused_modules=56` because the installed split-pack modules are included in
that count. The fixture completed with VM `0` and native `0`, and
`relink_result=rewritten`. The same run parsed seven
`vj.module-cache-reason.v1` JSONL records: the edited leaf reported
`exported-api-changed`, all four reverse dependents reported
`reverse-dependent-api-change`, and both unrelated modules reported
`cache_result=hit`, `action=reuse`, and `reason=valid-artifact`. This is bounded
evidence for API-closure rebuilding, eligible byte-for-byte preservation, and
machine-readable reason reporting.

### Stage12.2 complete invalidation matrix — 2026-08-31

The real `scripts/checks/stages/check_stage12_2_invalidation_matrix.py` gate
passed the full P1-02 matrix. Leaf implementation edits rebuilt exactly one
local module and exported-API edits rebuilt exactly the five-module affected
reverse-dependent closure; compiler-content changes and runtime-core input
changes rebuilt exactly those five local modules. Native `host` versus
`macos-x64` target selection created distinct cache objects. Deleting the
imported leaf rejected the run with a non-zero module-read diagnostic and did
not perform a partial stale rebuild. The focused matrix retained VM and native
success evidence for the valid leaf/API paths, while the deleted-module path
was explicitly negative. The command also passed Python syntax validation and
the current `Direct-run module cache ready`/`Split images ready` output forms.

These are VJ measurements, not Node comparisons. No competitiveness claim is
valid until the same hardware, application shape, Node version, workload,
environment, and measurement method are recorded for both runtimes.

### Stage12.2 artifact-class separation — 2026-08-31

The accepted artifact-class contract is
[`vj-runtime-artifact-class-contract-2026-08-31.md`](../../design/vj-runtime-artifact-class-contract-2026-08-31.md).
The focused `check_stage12_2_artifact_class_boundary.py` gate observed the
development cache manifest discriminator (`artifact=development-cache`),
distinct little-endian `VJBC` bytecode and `VJIM` startup-image headers, and a
target-native executable identity. It then ran relocated bytecode, startup
image, and source-free native artifacts from one fixture and rejected a
manifest changed to another artifact class before cache reuse, recovering via
source compilation. This closes only the P2-01 artifact-class separation cell;
startup-image field authentication, relocation, lazy restore, size policy, and
full clean-process image evidence remain open.

### Stage12.2 linked startup-image header — 2026-08-31

The v3 linked-image header contract is recorded in
[`vj-runtime-startup-image-header-contract-2026-08-31.md`](../../design/vj-runtime-startup-image-header-contract-2026-08-31.md).
The writer emits and the reader authenticates a fixed 104-byte little-endian
header containing version, word size, target triple, runtime/stdlib ABI,
capability mask, module count/fingerprint, payload size, and header/payload
checksums. `check_vj_startup_image_header_fields.py` passed a valid clean
`vj-server` VM restore and nine mutations rejected before VM creation;
prepared v2 remains a separate bytecode/state format. This closes only the
P2-01 header-definition cell; relocation, lazy restoration, size policy, and
the aggregate image gate remain open.

### Stage12.2 relocatable startup state — 2026-08-31

The relocatable-reference contract is recorded in
[`vj-runtime-relocatable-reference-contract-2026-08-31.md`](../../design/vj-runtime-relocatable-reference-contract-2026-08-31.md).
Prepared state uses direct primitive wire values only; heap aggregates,
closures/functions, boxed integers, raw VM/GC addresses, and process-owned
resources are rejected. Canonical module-qualified selections must resolve to
published module bindings, and unmatched or empty selections fail before an
image is written. `check_vj_startup_state_relocation_boundary.py` passed
primitive restore plus array/object/function negative cases; the existing
restore-order, v3 header-field, and P1 startup-report gates passed as
regression evidence. This closes only the P2-01 relocation-definition cell;
lazy restoration, size policy, and aggregate image evidence remain open.

### Stage12.2 lazy startup function/dependency restoration — 2026-08-31

The lazy materialization contract is recorded in
[`vj-runtime-lazy-startup-materialization-contract-2026-08-31.md`](../../design/vj-runtime-lazy-startup-materialization-contract-2026-08-31.md).
The VM loader now uses exported flags, initializer indices, and global-value
references as publication authority; a qualified path alone no longer eagerly
publishes a private linked definition. A real two-module prepared image left
`privateDependencyValue` cold through module load and primitive-state restore,
then materialized it once through the dependency owner's canonical cache during
`__vj_deserialize_main`. The focused lazy-dependency gate passed the prepared
VM run, native semantic control, and corrupt-image rejection, alongside the
header, relocation, restore-order, and P1 startup-report gates. This closes the
P2-01 lazy-restore cell only; size policy and aggregate image evidence remain
open.

### Stage12.2 startup-image size and memory-map policy — 2026-08-31

The size/mapping contract is recorded in
[`vj-runtime-startup-image-size-policy-2026-08-31.md`](../../design/vj-runtime-startup-image-size-policy-2026-08-31.md).
The complete v2/v3 image, including its header, is bounded at 512 MiB;
oversized writes and reads fail before output publication, allocation, or
mapping. Linked images use a read-only private Unix mapping owned by the
deserialized module, while prepared images use a bounded copy path for their
state blob. `check_vj_startup_image_size_policy.py` passed valid linked VM and
prepared restore, native control, and sparse oversized-image rejection; the
header, relocation, lazy, restore-order, and P1 aggregate gates passed as
regressions. This closes only the P2-01 size-policy cell; aggregate clean-
process source/image equivalence remains open.

### Stage12.2 aggregate clean-process startup image — 2026-08-31

`check_vj_startup_image_clean_process.py` built linked and prepared images,
relocated them into a clean launch directory, and restored each in a fresh
process without source/dependency files in the launch cwd. VM module loading,
prepared state restore, `__vj_deserialize_main`, and native semantic control
all passed; traces showed no source parse, semantic, IR, bytecode, or module-
cache compilation phases. Size, header, relocation, lazy, restore-order, and
P1 aggregate regressions passed. This closes the aggregate P2-01 image gate;
the next open row is P2-02 resource rehydration.

### Stage12.2 dedicated deserialize-main restore entry — 2026-08-31

Prepared startup has one explicit process-local handoff:
`__vj_deserialize_main` runs after fresh VM/module setup and primitive-state
restore, while source/native execution continues through ordinary `main`.
`check_vj_startup_deserialize_entry.py` passed prepared VM output, rejected a
prepared build without the hook, and passed the native source control. This
closes only the first P2-02 cell; resource rehydration and failure-boundary
evidence remain open.

### Stage12.2 live-resource rejection — 2026-08-31

The state codec now rejects active native resource IDs before encoding: DB
connections/results/pools/statements, sockets, and task handles are not
relocatable primitives. `check_vj_startup_live_resource_rejection.py` passed a
safe restore, rejected a preparation holding a live DB pool, and kept native
source control on ordinary `main`. This closes the live-resource cell; the
P2-02 failure-injection gate remains open.

### Stage12.2 task/event-loop owner rehydration slice — 2026-08-31

`check_vj_startup_resource_rehydration.py` passed a prepared restore where
`__vj_deserialize_main` created and waited for a worker task on the fresh VM
owner, while the native source control stayed on ordinary `main`. This is
the worker/event-loop slice of P2-02; DB pool, socket, and failure-injection
evidence are recorded below.

### Stage12.2 DB/socket resource rehydration slice — 2026-08-31

`check_vj_startup_db_socket_rehydration.py` passed a prepared restore that
created an in-memory SQLite connection and ephemeral loopback listener only in
`__vj_deserialize_main`, validated both, and explicitly closed them. Native
source control remained on ordinary `main`. Worker/event-loop plus DB pool and
socket evidence now exists; the P2-02 resource-rehydration cell is closed,
with restore-order, live-resource rejection, and failure-injection cells still
open.

### Stage12.2 explicit startup restore order — 2026-08-31

The prepared trace now records runtime → module → application state → external
resource/deserialize-main → listener → service in order. The dedicated gate
passed the complete sequence, rejected an image build without the restore
hook, and kept the native source control on ordinary `main`. This closes the
P2-02 order cell; live-resource rejection and failure-injection evidence
remain open.

### Stage12.2 restore failure-injection evidence — 2026-08-31

The failure-injection contract is recorded in
[`vj-runtime-startup-failure-injection-contract-2026-08-31.md`](../../design/vj-runtime-startup-failure-injection-contract-2026-08-31.md).
`check_vj_startup_failure_injection.py` passed missing-DB,
changed-environment, unavailable-port, and interrupted-initialization cases
against a prepared image. Missing DB, port contention, and interrupted
initialization each failed twice with the same runner diagnostic and no
external-end/listener/service phase; the interrupted listener port was
rebound after the child exited. Changed environment restored through the
current process environment, while native source control stayed on ordinary
`main`. This closes the P2-02 failure-injection evidence cell and full P2-02;
P2-03 is now the next open runtime task.

### Stage12.3 portable `.vjapp` launcher — 2026-08-31

The launcher contract is recorded in
[`vj-runtime-vjapp-launcher-contract-2026-08-31.md`](../../design/vj-runtime-vjapp-launcher-contract-2026-08-31.md).
`check_vj_vjapp_launcher.py` passed a source-free schema-1 portable bundle
through `vj start`, with the adjacent `vj-server` taking the runtime handoff;
the trace contained no compiler phases. Digest tampering, parent traversal,
and a native-executable entry kind were rejected before startup, and the same
fixture's native build/run control passed. This closes P2-03-01 only; the
next open cell is automatic cache/prepared/source selection for `vj run`.

### Stage12.3 automatic `vj run` artifact selection — 2026-08-31

The selection contract is recorded in
[`vj-runtime-run-artifact-selection-contract-2026-08-31.md`](../../design/vj-runtime-run-artifact-selection-contract-2026-08-31.md).
`vj run app.vj` now validates the same-stem prepared image's strict source
identity manifest and authenticated payload before considering the existing
run cache or source compilation. The focused
`check_vj_run_artifact_selection.py` gate passed prepared VM restore without
`source.parse`, invalidation after source mutation, valid cache reuse,
malformed-manifest rejection, and the native source control. This closes the
P2-03-02 cell; VJBlog ownership and the explicit production/clean-machine
launcher gates remain open.

### Stage12.3 VJBlog launcher ownership — 2026-08-31

The launcher ownership contract is recorded in
[`vj-runtime-vjblog-launcher-ownership-contract-2026-08-31.md`](../../design/vj-runtime-vjblog-launcher-ownership-contract-2026-08-31.md).
The real VM launcher gate passed first-run migration, API and React readiness,
linked-artifact/compiler-service reuse, stale identity replacement, killed
service recovery, launcher-only SIGTERM, clean exit, and release of both
reported ports. The native artifact gate passed compiler-free migration,
`/health`, and graceful SIGTERM shutdown. This closes the P2-03-03 cell;
explicit production policy and clean-machine request/shutdown remain open.

### Stage12.3 explicit VJBlog runtime-mode boundary — 2026-08-31

The runtime-mode contract is recorded in
[`vj-runtime-vjblog-runtime-mode-contract-2026-08-31.md`](../../design/vj-runtime-vjblog-runtime-mode-contract-2026-08-31.md).
Production mode rejects the development-only launcher and explicit VM mode;
missing native API/migration/manifest inputs in `auto` fail before artifact or
compiler discovery. `check_vjblog_runtime_mode_policy.py` passed all three
negative cases. The production native startup gate passed compiler-free
migration, `/health`, and graceful SIGTERM, and the VM fast-launcher gate
passed as a development control. This closes P2-03-04; only the clean-machine
request/shutdown gate remains in P2-03.

### Stage12.3 clean staged-package launcher evidence — 2026-08-31

`check_vjblog_clean_launcher.py` passed from an isolated staged VJBlog package
root with package-local `vj-express`: one command performed migration, reached
the API listener, served a real `/api/posts` request, and exited cleanly after
launcher SIGTERM with the API port released and compiler-service cleanup
complete. The VM+React ownership gate and production native artifact gate also
passed. This closes the P2-03 evidence cell and full P2-03.

### Stage12.3 published `vj-express` package closure — 2026-08-31

The package contract is recorded in
[`vj-express-published-package-contract-2026-08-31.md`](../../design/vj-express-published-package-contract-2026-08-31.md).
`check_express_published_package.py` passed exact npm/VJ manifest identity,
complete `npm pack` archive inventory, package-local source closure, and the
tampered-identity negative case. After extraction into a relocated temporary
package tree, VM migration/API and native O2 migration/API both passed. This
closes the P2-04-01 matrix cell; clean npm install, path/case/manifest/lockfile
relocation, fallback exclusion, and clean-machine startup remain open.

### Stage12.3 clean npm installation — 2026-08-31

The clean-install contract is recorded in
[`vj-express-clean-npm-install-contract-2026-08-31.md`](../../design/vj-express-clean-npm-install-contract-2026-08-31.md).
`check_express_clean_npm_install.py` passed an offline install from a real
`vj-express` archive into a repository-external consumer with isolated npm
configuration/cache. The generated lockfile, real package directory, exact
archive file set, no-symlink rule, and no-repository-path rule passed; the
tampered-version negative control was rejected by the identity gate. This
closes the P2-04-02 matrix cell; relocation semantics, fallback exclusion, and
clean-machine startup remain open.

### Stage12.3 package relocation matrix — 2026-08-31

The relocation contract is recorded in
[`vj-express-relocation-matrix-contract-2026-08-31.md`](../../design/vj-express-relocation-matrix-contract-2026-08-31.md).
`check_express_relocation_matrix.py` passed real archive installation into
nested, dotted, and space-containing external paths, exact manifest/lockfile
identity, bare and `vj-express/request` imports, and VM/native O2 execution.
The wrong-case import negative also passed after the package resolver began
requiring exact filesystem-component spelling on case-insensitive hosts. This
closes the P2-04-03 matrix cell; fallback exclusion and clean-machine startup
remain open.

### Stage12.3 no-local-fallback boundary — 2026-08-31

The no-fallback contract is recorded in
[`vj-express-no-local-fallback-contract-2026-08-31.md`](../../design/vj-express-no-local-fallback-contract-2026-08-31.md).
`check_express_no_local_fallback.py` passed the installed package's bare
import through VM and native O2 execution while a same-name local
`stdlib/express` decoy was present. Its missing-subpath negative failed in
both paths without resolving the decoy; the resolver now closes the package
at an existing ancestor `node_modules` owner. This closes the P2-04-04 matrix
cell; clean-machine startup remains open.

### Stage12.3 clean-machine package gate — 2026-08-31

The resolved contract and evidence are recorded in
[`vjblog-clean-machine-package-blocker-2026-08-31.md`](../../design/vjblog-clean-machine-package-blocker-2026-08-31.md).
`check_vjblog_clean_machine_package_blocker.py --runtime-root <target-runtime>
--vendor-root <target-vendor>` staged and packed a target-specific VJBlog npm
package with its complete relocatable VJ runtime, installed it with the real
`vj-express` archive into a repository-external consumer using isolated offline
npm state, and removed all external `VJ_*` inputs. The missing-runtime negative
failed closed; the positive path passed package-local VM API smoke, API and
migration native builds, SQLite migration, `npm start`, `/health`, `/api/posts`,
and clean shutdown. This closes
the P2-04-05 matrix cell.

### Stage12.4 canonical `Option` / `Result` representation — 2026-08-31

The representation contract is recorded in
[`vj-runtime-option-result-contract-2026-08-31.md`](../../design/vj-runtime-option-result-contract-2026-08-31.md).
`stdlib/std/result.vj` owns the only canonical source declarations for
`Option<T>` and `Result<T,E>` as generic tagged enums. The focused VM fixture
constructed and matched `None`, `Some`, `Ok`, and `Err`; the native pipeline
compiled and ran the same fixture; and the negative compiler fixture rejected
`Result::Ok("not-an-int")` under `Result<int,string>`. The semantic fix also
closed the generic nominal-shell hole that had accepted a concrete target from
a bare generic source. This closes only the P3-01 representation matrix cell;
propagation, serialization, FFI, async, ignored-result policy, and boundary
migration remain open.

### Stage12.4 P3-01 construction and matching — 2026-08-31

The construction/matching contract is recorded in
[`vj-runtime-option-result-construction-match-contract-2026-08-31.md`](../../design/vj-runtime-option-result-construction-match-contract-2026-08-31.md).
The existing enum constructor path remains the sole construction mechanism.
Match validation now checks the concrete enum owner, unit/tuple payload arity,
nested variant payloads, and literal payload assignability before binding.
The valid canonical fixture passed in the VM and in the complete fresh-cache
native pipeline (`278/278`); the negative `Option<int>::Some("not-an-int")`
pattern failed during semantic analysis with no object artifact. This closes
only the P3-01 construction/matching cell; propagation, serialization, FFI,
async, ignored-result policy, and boundary migration remain open.

### Stage12.4 P3-01 serialization — 2026-08-31

The serialization contract is recorded in
[`vj-runtime-option-result-serialization-contract-2026-08-31.md`](../../design/vj-runtime-option-result-serialization-contract-2026-08-31.md).
The VM and native JSON paths emit the same stable tagged-object wire shape for
`Option::None`, `Option::Some(7)`, `Result::Ok(7)`, and
`Result::Err("retry")`; unit variants omit `payload`, and payload variants
include it after `tag`. Variant construction now preserves the boxed VJ value
representation in bytecode and LLVM native lowering, and native serialization
resolves linked enum metadata before inspecting the discriminant. The
unsupported callable-payload negative fails closed in both paths. This closes
only the P3-01 serialization matrix cell; propagation, FFI, async, ignored
result policy, and boundary migration remain open.

### Stage12.4 P3-01 FFI — 2026-08-31

The FFI contract is recorded in
[`vj-runtime-option-result-ffi-contract-2026-08-31.md`](../../design/vj-runtime-option-result-ffi-contract-2026-08-31.md).
The public FFI now exposes only the explicit borrowed `FFI_TYPE_VJ_VALUE`
one-word boundary for canonical VJ values; `vj_value(vj_value)` parsing,
bidirectional marshalling, direct C identity calls, and raw struct rejection
are covered by `zig build test-ffi` (`31/31`). The same canonical variant
serialization fixtures continue to pass in VM and native paths. This closes
only the P3-01 FFI matrix cell; async, ignored-result policy, and boundary
migration remain open.

### Stage12.4 P3-01 async behavior — 2026-08-31

The async contract is recorded in
[`vj-runtime-option-result-async-contract-2026-08-31.md`](../../design/vj-runtime-option-result-async-contract-2026-08-31.md).
The native task-to-Promise bridge now converts the boxed Promise value to the
raw lookup handle at its ABI boundary, and libuv completion resolves detached
Promises after releasing the realm mutex. Native variant matching compares the
unboxed stored tag with the raw discriminant. The timer/`Result` positive
fixture passed in VM and native lanes; the invalid async constructor fixture
passed the native negative diagnostics row. Ignored-result policy, resource
boundary migration, cancellation/fatal-error expansion, and the aggregate
P3-01 evidence gate remain open.

### Stage12.4 P3-01 ignored-result diagnostics — 2026-08-31

The policy is recorded in
[`vj-runtime-option-result-ignored-diagnostics-contract-2026-08-31.md`](../../design/vj-runtime-option-result-ignored-diagnostics-contract-2026-08-31.md).
The semantic type-checker rejects a bare canonical `Result<T,E>` expression
statement and accepts explicit `let _ = ...` consumption. VM positive and
negative compilation evidence passed, and the filtered native pipeline passed
both rows (`2/2`). Resource-boundary migration, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.

### Stage12.4 P3-01 process-channel Option boundary — 2026-08-31

The process-channel boundary contract is recorded in
[`vj-runtime-option-result-process-channel-contract-2026-08-31.md`](../../design/vj-runtime-option-result-process-channel-contract-2026-08-31.md).
`std.process.receiveFrame` now exposes `Option<string>` at the public boundary:
complete frames are `Some(payload)`, and timeout/EOF/invalid input or framing
are `None`; the internal raw builtin is not exposed as a compatibility path.
The owning IR unit-variant lowering now emits `IR_VARIANT_IS`, so the tagged
object is matched consistently by VM and native backends.

Direct bytecode VM builds/runs passed the process-channel Some/None fixture and
the invalid-handle negative fixture. Separately built native executables passed
both fixtures, and `VJ_TEST_FILTER=process_contracts zig build
test-native-pipeline` passed. This closes only the process-channel boundary
matrix cell; remaining resource-boundary migration, cancellation/fatal-error
expansion, and the aggregate P3-01 gate remain open.

### Stage12.5 P3-01 filesystem directory Option boundary — 2026-08-31

The filesystem directory boundary contract is recorded in
[`vj-runtime-option-result-filesystem-directory-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-directory-contract-2026-08-31.md).
`std.fs.readDirNext` now exposes `Option<string>`: a directory entry is
`Some(name)`, while end-of-directory and invalid/closed/wrong-kind or
unsupported enumeration are `None`; the private raw builtin is not exposed as
a compatibility path.

The direct bytecode VM fixture and separately built native fixture passed the
`Some` and closed-handle `None` paths, and the existing filesystem stdlib/native
pipeline checker passed. This closes only the directory-enumeration matrix
cell; file-content/handle migration, error classification, remaining resource
boundaries, cancellation/fatal-error expansion, and the aggregate P3-01 gate
remain open.

### Stage12.6 P3-01 filesystem chunk and offset Option boundaries — 2026-08-31

The filesystem chunk and offset contracts are recorded in
[`vj-runtime-option-result-filesystem-chunk-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-chunk-contract-2026-08-31.md)
and
[`vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md).
`std.fs.readChunk` exposes `Option<string>` for non-empty chunks and
EOF/invalid/closed handles; `std.fs.tell` exposes `Option<int>` for valid
offsets and invalid/closed handles. The private raw builtins are not public
compatibility paths.

The direct VM/native fixtures and the existing filesystem handle checker passed
the positive and negative cases. This closes only these two filesystem matrix
cells; content/stat/operation migration, error classification, remaining
resource boundaries, cancellation/fatal-error expansion, and aggregate P3-01
evidence remain open.

### Stage12.7 P3-01 network poll Option boundary — 2026-08-31

The network poll contract is recorded in
[`vj-runtime-option-result-network-poll-contract-2026-08-31.md`](../../design/vj-runtime-option-result-network-poll-contract-2026-08-31.md).
`std.net.serverPoll` and the thin HTTP/WebSocket poll modules now expose
`Option<string>`: real listener events are `Some(event)`, while timeout and
invalid/stopped server polling are `None`; the raw builtin is not a public
compatibility path.

The direct bytecode VM and separately built native fixture exercised a real
listener and curl client, passed the `Some` response-event path, and passed the
invalid-server `None` path. This closes only the network-poll matrix cell;
client/server-result migration, network error classification, remaining
resource boundaries, cancellation/fatal-error expansion, and aggregate P3-01
evidence remain open.

### Stage12.8 P3-01 database column-name Option boundary — 2026-08-31

The database column-name contract is recorded in
[`vj-runtime-option-result-database-column-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-column-contract-2026-08-31.md).
`std.db.colName` now exposes `Option<string>`: valid names are `Some(name)`,
while invalid result/index and unavailable-name cases are `None`; the raw
builtin is not a public compatibility path.

The direct VM/native SQLite fixture passed valid `Some("id")` and invalid-index
`None`, with explicit result/connection cleanup. This closes only the database
column-name matrix cell; connection/query/execution/value/error migration,
remaining resource boundaries, cancellation/fatal-error expansion, and
aggregate P3-01 evidence remain open.

### Stage12.9 P3-01 filesystem read Result boundary — 2026-08-31

The filesystem read contract is recorded in
[`vj-runtime-option-result-filesystem-read-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-read-contract-2026-08-31.md).
`std.fs.readResult` now exposes `Result<string, object>` with `Ok(contents)` on
success and `Err(IOError)` on read failure; the existing structured
`_fs_read_checked` error payload is preserved at this public boundary.

The direct VM/native fixture passed successful temporary-file reading and the
missing-file `notFound` error with stable filesystem domain and read operation.
This closes only the filesystem-read matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence gates
remain open.

### Stage12.10 P3-01 filesystem write Result boundary — 2026-08-31

The filesystem write contract is recorded in
[`vj-runtime-option-result-filesystem-write-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-write-contract-2026-08-31.md).
`std.fs.writeResult` now exposes `Result<bool, object>` with `Ok(true)` on
success and `Err(IOError)` on failure, preserving the existing structured
filesystem error payload at the public boundary.

The direct VM/native fixture passed successful temporary-file overwrite and
readback plus missing-parent `notFound` error with stable filesystem domain and
write operation. This closes only the filesystem-write matrix cell; remaining
filesystem, database, package, cancellation/fatal-error, and aggregate P3-01
evidence gates remain open.

### Stage12.15 P3-01 filesystem permission-update Result boundary — 2026-08-31

The filesystem permission-update contract is recorded in
[`vj-runtime-option-result-filesystem-set-permissions-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-set-permissions-contract-2026-08-31.md).
`std.fs.setPermissionsResult` now exposes `Result<bool, object>` with `Ok(true)`
on success and `Err(IOError)` on failure, preserving the structured
filesystem error payload at the public boundary.

The direct VM/native fixture passed real temporary-file permission update and
missing-path `notFound` handling with stable filesystem domain and
setPermissions operation. This closes only the permission-update matrix cell;
remaining filesystem, database, package, cancellation/fatal-error, and
aggregate P3-01 evidence gates remain open.

### Stage12.17 P3-01 filesystem temporary-directory Result boundary — 2026-08-31

The temporary-directory contract is recorded in
[`vj-runtime-option-result-filesystem-temp-dir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-temp-dir-contract-2026-08-31.md).
`std.fs.tempDirResult` now exposes `Result<string, object>` with `Ok(path)` on
success and `Err(IOError)` on failure, preserving the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real temporary-directory creation and an
invalid-component error with stable filesystem domain and tempDir operation.
This closes only the temporary-directory matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.18 P3-01 filesystem file-size Result boundary — 2026-08-31

The filesystem file-size contract is recorded in
[`vj-runtime-option-result-filesystem-file-size-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-file-size-contract-2026-08-31.md).
`std.fs.fileSizeResult` now exposes `Result<int, object>` with `Ok(size)` on
success and `Err(IOError)` on failure; the direct checked builtin preserves
the structured filesystem error payload at the public boundary.

The direct VM/native fixture passed exact size for a real temporary file and
missing-path `notFound` handling with stable filesystem domain and fileSize
operation. This closes only the file-size matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.19 P3-01 filesystem last-modified Result boundary — 2026-08-31

The filesystem last-modified contract is recorded in
[`vj-runtime-option-result-filesystem-last-modified-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-last-modified-contract-2026-08-31.md).
`std.fs.lastModifiedResult` now exposes `Result<int, object>` with `Ok(timestamp)`
on success and `Err(IOError)` on failure; the direct checked builtin preserves
the structured filesystem error payload at the public boundary.

The direct VM/native fixture passed a real temporary-file timestamp and
missing-path `notFound` handling with stable filesystem domain and
lastModified operation. This closes only the last-modified matrix cell;
remaining filesystem, database, package, cancellation/fatal-error, and
aggregate P3-01 evidence gates remain open.

### Stage12.20 P3-01 filesystem is-file Result boundary — 2026-08-31

The filesystem regular-file contract is recorded in
[`vj-runtime-option-result-filesystem-is-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-file-contract-2026-08-31.md).
`std.fs.isFileResult` now exposes `Result<bool, object>` with `Ok(true)` for a
regular file, `Ok(false)` for an existing directory, and `Err(IOError)` for a
stat failure. The direct checked builtin preserves the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real-file, real-directory, and missing-path
`notFound` handling with stable filesystem domain and isFile operation. This
closes only the is-file matrix cell; remaining filesystem, database, package,
cancellation/fatal-error, and aggregate P3-01 evidence gates remain open.

### Stage12.21 P3-01 filesystem is-directory Result boundary — 2026-08-31

The filesystem directory-classification contract is recorded in
[`vj-runtime-option-result-filesystem-is-dir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-is-dir-contract-2026-08-31.md).
`std.fs.isDirResult` now exposes `Result<bool, object>` with `Ok(true)` for a
directory, `Ok(false)` for an existing regular file, and `Err(IOError)` for a
stat failure. The direct checked builtin preserves the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real-directory, real-file, and missing-path
`notFound` handling with stable filesystem domain and isDir operation. This
closes only the is-directory matrix cell; remaining filesystem, database,
package, cancellation/fatal-error, and aggregate P3-01 evidence gates remain
open.

### Stage12.22 P3-01 filesystem copy-file Result boundary — 2026-08-31

The filesystem file-copy contract is recorded in
[`vj-runtime-option-result-filesystem-copy-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-copy-file-contract-2026-08-31.md).
`std.fs.copyFileResult` now exposes `Result<bool, object>` with `Ok(true)`
after successful copy and stream closure, and `Err(IOError)` on validation or
I/O failure. The direct checked builtin preserves the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real temporary-file copy/readback and
missing-source `notFound` handling with stable filesystem domain and copyFile
operation. This closes only the copy-file matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.23 P3-01 database connection Result boundary — 2026-08-31

The database connection contract is recorded in
[`vj-runtime-option-result-database-connect-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-connect-contract-2026-08-31.md).
`std.db.connectResult` now exposes `Result<int, object>` with `Ok(handle)` for
a real SQLite connection and `Err(error)` for invalid URLs, unavailable
drivers, or connection failure, preserving stable DB error fields at the
public boundary.

The direct VM/native fixture passed real SQLite success and structured
`unsupportedDriver` plus `invalidConnectionString` failures, and the database
inventory check passed with the checked builtin registered in LLVM. This
closes only the database connection matrix cell; remaining database,
filesystem, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.24 P3-01 database execution Result boundary — 2026-08-31

The database execution contract is recorded in
[`vj-runtime-option-result-database-exec-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-exec-contract-2026-08-31.md).
`std.db.execResult` now exposes `Result<int, object>` with `Ok(affectedRows)`,
including valid `Ok(0)`, and `Err(error)` for invalid arguments,
invalid connections, and preparation/step failures, preserving stable DB
error fields and the driver error code.

The direct VM/native fixture passed real SQLite `Ok(0)` DDL, malformed-SQL
`executionFailed`, and invalid-connection `invalidConnection`; the database
inventory check passed with the checked builtin registered in LLVM. This
closes only the database execution matrix cell; remaining database,
filesystem, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.25 P3-01 database query Result boundary — 2026-08-31

The database query contract is recorded in
[`vj-runtime-option-result-database-query-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-query-contract-2026-08-31.md).
`std.db.queryResult` now exposes `Result<int, object>` with
`Ok(resultHandle)` for a successful SELECT and `Err(error)` for invalid
arguments, invalid connections, preparation/query failures, and result-handle
allocation failures. The result handle remains caller-owned and is released by
`std.db.resultFree`; stable DB error fields and the owning driver error code
are preserved.

The direct VM/native fixture passed real SQLite query/value/result-free,
malformed-SQL `queryFailed`, and invalid-connection `invalidConnection`; the
database inventory check passed with the checked builtin registered in LLVM.
This closes only the database query matrix cell; remaining database,
filesystem, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.26 P3-01 database parameterized execution Result boundary — 2026-08-31

The parameterized execution contract is recorded in
[`vj-runtime-option-result-database-exec-params-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-exec-params-contract-2026-08-31.md).
`std.db.execParamsResult` now exposes `Result<int, object>` with
`Ok(affectedRows)` after binding a documented `[any]` array, and `Err(error)`
for invalid arguments/connections, parameter binding failures, and
preparation/execution failures. The checked VM/native paths release failed
statements directly and preserve stable DB error fields plus driver codes.

The direct VM/native fixture passed real SQLite parameterized INSERT,
invalid-connection `invalidConnection`, and malformed-SQL `executionFailed`;
the database inventory check passed with the checked builtin registered in
LLVM. This closes only the parameterized execution matrix cell; remaining
database, filesystem, package, cancellation/fatal-error, and aggregate P3-01
evidence gates remain open.

### Stage12.27 P3-01 database parameterized query Result boundary — 2026-08-31

The parameterized query contract is recorded in
[`vj-runtime-option-result-database-query-params-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-query-params-contract-2026-08-31.md).
`std.db.queryParamsResult` now exposes `Result<int, object>` with
`Ok(resultHandle)` after binding a documented `[any]` array, and `Err(error)`
for invalid arguments/connections, parameter binding failures,
preparation/query failures, and result-handle allocation failures. The checked
VM/native paths transfer result ownership only after successful execution and
release failed statements and result handles directly.

The direct VM/native fixture passed real SQLite parameterized value and empty
result cases, malformed-SQL `queryFailed`, and invalid-connection
`invalidConnection`; the database inventory check passed with 35 public
functions and the checked builtin registered in LLVM. This closes only the
parameterized query matrix cell; remaining database value conversion,
filesystem, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.28 P3-01 database string-value Option boundary — 2026-08-31

The string-value contract is recorded in
[`vj-runtime-option-result-database-string-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-string-value-contract-2026-08-31.md).
`std.db.getStrResult` now exposes `Option<string>`: a present value,
including `Some("")`, is distinct from SQL NULL and invalid result/column
cases, which return `None`. The checked VM/native paths preserve the driver's
null result and release temporary text buffers after boxing real strings.

The direct VM/native fixture passed real SQLite empty-text `Some("")`, SQL
NULL, invalid-column, and invalid-result cases; the database inventory check
passed with 36 public functions and the checked builtin registered in LLVM.
This closes only the string-value matrix cell; remaining database value
conversion, filesystem, package, cancellation/fatal-error, and aggregate
P3-01 evidence gates remain open.

### Stage12.29 P3-01 database integer-value Option boundary — 2026-08-31

The integer-value contract is recorded in
[`vj-runtime-option-result-database-integer-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-integer-value-contract-2026-08-31.md).
`std.db.getIntResult` now exposes `Option<int>`: present values, including
`Some(0)`, remain distinct from SQL NULL and invalid result/column cases,
which return `None`. The checked VM/native paths inspect the driver's null
state before boxing a valid integer.

The direct VM/native fixture passed real SQLite `Some(0)`, `Some(42)`, SQL
NULL, invalid-column, and invalid-result cases; the database inventory check
passed with 37 public functions and the checked builtin registered in LLVM.
This closes only the integer-value matrix cell; remaining database value
conversion, filesystem, package, cancellation/fatal-error, and aggregate
P3-01 evidence gates remain open.

### Stage12.30 P3-01 database result-iteration Option boundary — 2026-08-31

The result-iteration contract is recorded in
[`vj-runtime-option-result-database-next-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-next-contract-2026-08-31.md).
`std.db.nextResult` now exposes `Option<bool>`: row advancement is
`Some(true)`, EOF is `Some(false)`, and invalid or closed result handles are
`None`. The checked VM/native paths validate the handle before calling the
driver, preserving EOF separately from invalid state.

The direct VM/native fixture passed real SQLite two-row iteration, EOF,
released-handle, and invalid-handle cases; the database inventory check passed
with 38 public functions and the checked builtin registered in LLVM. This
closes only the iteration matrix cell; remaining database value conversion,
filesystem, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.31 P3-01 database floating-point-value Option boundary — 2026-08-31

The floating-point value contract is recorded in
[`vj-runtime-option-result-database-float-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-float-value-contract-2026-08-31.md).
`std.db.getFloatResult` now exposes `Option<float>`: SQL REAL values,
including `Some(0.0)`, remain distinct from SQL NULL and invalid result/column
cases, which return `None`. The checked VM/native paths inspect the driver's
null state before converting the double and native boxing preserves the VJ
IEEE-754 representation.

The direct VM/native fixture passed real SQLite `Some(0.0)`, `Some(1.5)`, SQL
NULL, invalid-column, and invalid-result cases; the database inventory check
passed with 39 public functions and the checked builtin registered in LLVM.
This closes only the floating-point value matrix cell; remaining database
blob/bool conversion, filesystem, package, cancellation/fatal-error, and
aggregate P3-01 evidence gates remain open.

### Stage12.32 P3-01 database boolean-value Option boundary — 2026-08-31

The boolean value contract is recorded in
[`vj-runtime-option-result-database-bool-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-bool-value-contract-2026-08-31.md).
`std.db.getBoolResult` now exposes `Option<bool>`: SQL boolean encodings,
including `Some(false)`, remain distinct from SQL NULL and invalid
result/column cases, which return `None`. The checked VM/native paths inspect
the driver's null state before conversion and use the canonical tagged boolean
representation.

The direct VM/native fixture passed real SQLite `Some(false)`, `Some(true)`,
SQL NULL, invalid-column, and invalid-result cases; the database inventory
check passed with 40 public functions and the checked builtin registered in
LLVM. This closes only the boolean value matrix cell; remaining database blob
conversion, filesystem, package, cancellation/fatal-error, and aggregate
P3-01 evidence gates remain open.

### Stage12.32 P3-01 database boolean-value Option boundary — 2026-08-31

The boolean value contract is recorded in
[`vj-runtime-option-result-database-bool-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-bool-value-contract-2026-08-31.md).
`std.db.getBoolResult` now exposes `Option<bool>`: SQL boolean encodings,
including `Some(false)`, remain distinct from SQL NULL and invalid
result/column cases, which return `None`. The checked VM/native paths inspect
the driver's null state before conversion and use the canonical tagged boolean
representation.

The direct VM/native fixture passed real SQLite `Some(false)`, `Some(true)`,
SQL NULL, invalid-column, and invalid-result cases; the database inventory
check passed with 40 public functions and the checked builtin registered in
LLVM. This closes only the boolean value matrix cell; remaining database blob
conversion, filesystem, package, cancellation/fatal-error, and aggregate
P3-01 evidence gates remain open.

### Stage12.16 P3-01 filesystem temporary-file Result boundary — 2026-08-31

The temporary-file contract is recorded in
[`vj-runtime-option-result-filesystem-temp-file-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-temp-file-contract-2026-08-31.md).
`std.fs.tempFileResult` now exposes `Result<string, object>` with `Ok(path)` on
success and `Err(IOError)` on failure, preserving the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real temporary-file creation and an
invalid-component error with stable filesystem domain and tempFile operation.
This closes only the temporary-file matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.11 P3-01 filesystem directory-list Result boundary — 2026-08-31

The filesystem directory-list contract is recorded in
[`vj-runtime-option-result-filesystem-list-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-list-contract-2026-08-31.md).
`std.fs.listDirResult` now exposes `Result<[string], object>` with
`Ok(entries)` on success and `Err(IOError)` on failure, preserving the
structured filesystem error payload at the public boundary.

The direct VM/native fixture passed real temporary-directory entries and the
missing-directory `notFound` error with stable filesystem domain and listDir
operation. This closes only the directory-list matrix cell; remaining
filesystem, database, package, cancellation/fatal-error, and aggregate P3-01
evidence gates remain open.

### Stage12.12 P3-01 filesystem recursive-directory Result boundary — 2026-08-31

The recursive-directory contract is recorded in
[`vj-runtime-option-result-filesystem-mkdir-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-mkdir-contract-2026-08-31.md).
`std.fs.mkdirAllResult` now exposes `Result<bool, object>` with `Ok(true)` on
successful tree creation and `Err(IOError)` on failure, preserving the
structured filesystem error payload at the public boundary.

The direct VM/native fixture passed nested temporary-tree creation and a
blocking-file `notDirectory` error with stable filesystem domain and mkdirAll
operation. This closes only the recursive-directory matrix cell; remaining
filesystem, database, package, cancellation/fatal-error, and aggregate P3-01
evidence gates remain open.

### Stage12.13 P3-01 filesystem delete Result boundary — 2026-08-31

The filesystem delete contract is recorded in
[`vj-runtime-option-result-filesystem-delete-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-delete-contract-2026-08-31.md).
`std.fs.deleteResult` now exposes `Result<bool, object>` with `Ok(true)` on
successful deletion and `Err(IOError)` on failure, preserving the structured
filesystem error payload at the public boundary.

The direct VM/native fixture passed real temporary-file deletion and the
second-delete `notFound` error with stable filesystem domain and delete
operation. This closes only the delete matrix cell; remaining filesystem,
database, package, cancellation/fatal-error, and aggregate P3-01 evidence
gates remain open.

### Stage12.14 P3-01 filesystem permissions Result boundary — 2026-08-31

The filesystem permission-read contract is recorded in
[`vj-runtime-option-result-filesystem-permissions-contract-2026-08-31.md`](../../design/vj-runtime-option-result-filesystem-permissions-contract-2026-08-31.md).
`std.fs.permissionsResult` now exposes `Result<int, object>` with `Ok(mode)` on
success and `Err(IOError)` on failure, preserving the structured filesystem
error payload at the public boundary.

The direct VM/native fixture passed real temporary-file permission reading and
missing-path `notFound` handling with stable filesystem domain and permissions
operation. This closes only the permission-read matrix cell; remaining
filesystem, database, package, cancellation/fatal-error, and aggregate P3-01
evidence gates remain open.

### B01 initial cross-runtime evidence

The first executable harness is
[`scripts/benchmarks/run_node_vj_http_benchmark.sh`](../../../scripts/benchmarks/run_node_vj_http_benchmark.sh).
On 2026-08-26 it ran two rounds of the same health and routed-JSON workload
with Node.js v24.14.1 / Express 5.2.1 and the current Debug VJ artifact, using
400 requests at concurrency 16:

| Runtime | Time to readiness | Throughput | p95 latency | RSS | Shutdown |
|---|---:|---:|---:|---:|---|
| Node/Express | 59-86 ms | 23.3k-25.1k req/s | 1.10-1.38 ms | 69.2-69.4 MiB | graceful |
| VJ/`vj-express` | 604-631 ms | 292.5-292.6 req/s | 55.9-56.2 ms | 58.3-58.3 MiB | forced after 2 s |

This is a valid initial baseline, not a production win claim: VJ used a warm
source/module cache and a Debug artifact, the workload is intentionally small,
and the result does not yet cover VJBlog's full database/API path, cold
filesystem/cache, packaged artifacts, streaming, CPU-bound work, or multi-core
scaling. The raw report was emitted to
`/tmp/vj-node-express-baseline.json` by the command above.

### Readiness metric correction — 2026-08-30

The latest isolated native VJBlog probe recorded `native.listener.ready` at
`81.227 ms`, but the process-spawn-to-first-`GET /health 200` loop measured
`817.317 ms`. Subsequent `/health` requests were about `14 ms` and
`/api/metadata` about `16 ms`. The matrix therefore treats listener readiness,
first application response, and steady-state request latency as separate axes;
the first-health value must not be presented as pure engine startup. This is a
measurement correction, not a Node performance claim. A directly equivalent
Node VJBlog API baseline is still required.

### Runtime source-read boundary — 2026-08-31

The execution-mode contract now has direct startup evidence for source access:
source `vj run` records `source.parse`, while `.vjbc` startup through `vj run`
and `vj-server`, plus direct native artifact startup, all succeed after the
source file is deleted and record no source/semantic/IR/bytecode compiler
phases. This closes the source-read definition slice of P0-01 only; compiler
process, mutable-cache, invalidation, and complete per-mode phase evidence
remain open.

### Runtime compiler-process boundary — 2026-08-31

The current boundary is explicit: ordinary source `vj run` and `vj build`
compile in the invoking `vj` process; only the explicit `vj compiler-service`
command creates a persistent separate VJ compiler process. Artifact `vj run`,
`vj-server`, and direct native startup do not invoke that process. The focused
checker observed the service process through `ps`, completed its socket quit
protocol, and separately verified VM source plus source-free bytecode/native
startup with no compiler phases. This closes the compiler-process definition
slice of P0-01 only; mutable cache and invalidation semantics remain open.

### Runtime mutable-cache boundary — 2026-08-31

The focused execution-mode checker now proves cache ownership at the real CLI
boundaries: cached source `vj run` writes a run-cache bytecode/manifest pair;
cached native `vj build` writes a native object under `VJ_CACHE`; and
`--no-cache` leaves its configured build-cache root absent. After source
deletion, artifact `vj run`, direct native startup, and `vj-server` all run
with explicit writable cache paths but create no development cache. This
closes the mutable-cache definition slice of P0-01 only; invalidation and
complete per-mode phase evidence remain open.

### Runtime invalidation boundary — 2026-08-31

The execution-mode checker now exercises the owning invalidation paths:
mutating the run-cache ABI and source/dependency inputs forces source
rebuilds; changing source inputs forces a native cache fingerprint miss and
native output change; corrupt bytecode and startup-image payloads are rejected
with non-zero startup; and a valid startup image still runs with VM output
`2/4`. The contract records exact runtime/target/staged-dependency rejection
rules, while native target/package-layout validation remains a release gate.
This closes the invalidation-definition slice of P0-01 only; the CLI fixture
and complete per-mode phase evidence remain open.

### Runtime CLI contract fixture — 2026-08-31

`python3 scripts/checks/runtime/check_vj_runtime_execution_modes.py` is now
the executable CLI fixture for all current Runtime Superset mode paths. It
covers source VM run, startup-image preparation and start, bytecode/native
build, direct native start, `vj-server`, explicit compiler-service ownership,
unsupported mode spellings, and incomplete prepared-image selection. It
asserts VM/native output plus source-free artifact traces and passed on the
current macOS artifact. This closes the CLI-fixture slice of P0-01 only; the
complete per-mode phase evidence gate remains open.

### Runtime complete process traces — 2026-08-31

The executable mode checker passed with separate trace validation for source
VM compilation/execution, bytecode artifact startup, startup-image startup,
`vj-server`, and direct native startup. The stage listener checker also passed
for the real VM/native listener fixture. Trace records use `vj.startup.v1` and
the server lifecycle now emits `startup.end`; no compiler phases are inferred
for artifact/native startup. This closes the complete process-trace evidence
gate and P0-01.

### Node-class baseline inventory — 2026-08-31

[`docs/design/vj-node-class-baseline-inventory-2026-08-31.md`](../../design/vj-node-class-baseline-inventory-2026-08-31.md)
records the current official Node capability surface and maps each item to
observed VJ evidence or an explicitly open/partial state. The inventory keeps
HTTP/routing smoke, VM/native parity, streaming/backpressure, aborts, TLS,
worker failure, clean installation, and deployment claims separate. This
closes the P0-02 baseline-inventory slice only; responsibility classification
and executable acceptance rows remain open.

### Node-class primary ownership classification — 2026-08-31

The baseline inventory now gives each Node-class capability one primary VJ
owner: language, stdlib, runtime, framework, toolchain, package, or
deployment. Cross-layer use is recorded without creating duplicate task
ownership. This closes the P0-02 responsibility-classification slice only;
explicit non-goals, executable acceptance rows, and mismatch review remain
open.

### Node-class explicit non-goals — 2026-08-31

The baseline inventory explicitly excludes silent assumptions of JavaScript/npm
drop-in compatibility, HTTP/2/3 and TLS automation, streaming/backpressure or
abort parity, Node worker/cluster API compatibility, benchmark guarantees, and
clean-machine package/deployment closure. Partial and open capabilities remain
visible and retain their own future gates. This closes the P0-02 non-goal
definition slice only; executable acceptance rows and mismatch review remain
open.

### Node-class acceptance-row registry — 2026-08-31

The stable registry
`scripts/checks/runtime/check_vj_node_capability_acceptance_matrix.py` now
contains one unique row for each of the 22 baseline capabilities. Every row
has a primary owner, positive fixture/command, negative invariant, and
VM/native applicability; seven pending positive fixtures remain explicitly
`open`. The registry audit passed without converting those pending rows into
capability evidence. This closes the P0-02 acceptance-row definition slice
only; mismatch review remains open.

### Node comparison mismatch review — 2026-08-31

The current Node/VJ comparison now has an executable review contract. The
`shape` and `middleware` public-handler fixture pairs use the same three
routes, methods, request values, exact response assertions, and keep-alive
client shape; the direct `/native` frame/sink pair remains a separate lane.
The generic comparison defaults to `BENCHMARK_NATIVE_ROUTE_PLAN=0`, while the
explicit route-plan specialization is labelled separately so its summary
cannot merge with the generic handler lane. `python3
scripts/checks/runtime/check_vj_node_comparison_mismatch_review.py --self-test`
passed and rejected both route and route-plan mismatch mutations. This closes
the P0-02 mismatch-review evidence gate only; the Node capability registry's
seven open/partial positive rows and the broader statistical benchmark remain
open.

### Runtime execution-mode contract — 2026-08-31

The five Runtime Superset mode names now have one accepted semantic contract:
`run` is development VM/cache execution; `prepare` produces a prepared image;
`start` starts an already-built artifact; `build` emits bytecode or native
artifacts; and `native` names the native-AOT build lane. The current CLI
spellings are explicit: `vj run`, `vj build --emit prepared-startup-image`,
direct artifact/`vj-server` startup, and `vj build --emit bytecode|exe`.
`vj prepare`, `vj start`, and `vj native` are observed fail-closed unknown
commands, not compatibility aliases. `python3 scripts/checks/runtime/check_vj_runtime_execution_modes.py`
proved VM source output `2/4`, native artifact output `2/4`, and non-zero
rejection of invalid mode spellings and incomplete prepared-image selection.
This closes the semantic-definition slice of M03/P0-01 only; startup phase
traces, cache-write/read permissions, and full invalidation evidence remain
open.

### Startup-image restore-order contract — 2026-08-31

The first P0-03 exclusive-capability cell now has an explicit contract in
`docs/design/vj-startup-image-restore-order-contract-2026-08-31.md`. It
distinguishes v1 linked-bytecode execution from v2 prepared-state restore and
requires validation → fresh VM → module publication → initializer skip →
primitive-state restore → one `__vj_deserialize_main` call → process-local
resource/listener setup. The focused gate passed on the current macOS arm64
Debug artifact, including corrupt-image rejection before restore, explicit
preparation-policy rejection, and a separate native AOT source fixture lane.
This is semantics/order evidence only; source/image equivalence, two-process
state isolation, VJBlog rollout, and startup-performance credit remain open.

### Native artifact and portable `vjapp` contract — 2026-08-31

The next P0-03 definition slice is recorded in
`docs/design/vj-native-artifact-vjapp-contract-2026-08-31.md`. It gives `.vjbc`
relocation and target-qualified native executable startup separate identities,
and specifies a future manifest/digest/asset/entry contract for `.vjapp`.
The focused gate passed with relocated bytecode, source-free native execution,
corrupted-bytecode rejection, and fail-closed `vjapp` operations. This is
artifact semantics evidence only; no `vjapp` launcher, clean-machine package,
or cross-target native portability claim is assigned.

### GC, allocation-region, pinning, and external-resource boundary — 2026-08-31

`docs/design/vj-runtime-gc-resource-boundary-contract-2026-08-31.md` now owns
the P0-03 GC/resource boundary. It records borrowed GC objects plus explicit
root/pin/write-barrier rules, the distinction between the VM GC allocation list
and the thread-local native HTTP request scope, promotion before escaped
request storage is released, and explicit close/free ownership for external
handles. The focused checker passed the GC C++ suite, VM/native GC and
resource fixtures, and the real native HTTP request fixture; its output
observed both escaped promotion and non-escaping cleanup. The full
`test-native-runtime-strings` aggregate is not part of this claim because its
unrelated async future test did not terminate on this host.

### Task/actor ownership, supervision, and recovery — 2026-08-31

`docs/design/vj-runtime-task-actor-supervision-contract-2026-08-31.md` now
owns the P0-03 task/actor boundary. The current VM/native task record is
admitted to one owner VM and pumped only by its owner; futures preserve
terminal success/failure/cancellation observations independently of the
executor. Timeout is non-terminal, queued shutdown cancels and releases
queued arguments, and running callbacks finish. CAF-backed mailboxes remain
explicit handles with close/send-after-close failure semantics; no implicit
parent-child supervision or transparent retry is claimed. The focused checker
passed C++ async `61/61`, task VM/native lifecycle and failure/cancellation/
timeout/close parity, explicit recovery in both lanes, and mailbox positive/
negative VM/native evidence. This is ownership/recovery evidence only; durable
workflow state, distributed actors, preemptive cancellation, and public actor
syntax remain open.

### Durable Workflow state and snapshot boundary — 2026-08-31

`docs/design/vj-runtime-durable-workflow-state-contract-2026-08-31.md` now
owns the P0-03 durable state boundary. Instance generations, root and nested
snapshots, timers/events/task results/retries, idempotency records, claim
leases, and audit records have separate ownership and recovery rules. Restore
is source/artifact-bound and rejects invalid identity or live duplicate claims;
completion advances the generation only after resumed state is durable. Raw
process/VM/GC pointers and live external resources remain outside serialized
state. The focused checker passed the SQLite store, runtime snapshot,
idempotency crash/result, cancellation, timer identity, VM compensation, and
native compensation evidence, including their negative recovery assertions.
This is durable Workflow-state evidence only; it does not claim a general VM
heap image, durable mailbox, distributed exactly-once execution, or clean
package release.

### C ABI, C++ embedding, and foreign-host boundary — 2026-08-31

`docs/design/vj-runtime-c-abi-embedding-foreign-host-contract-2026-08-31.md`
now owns the C ABI/embedding boundary. Runtime, VM, core-ABI, and
Workflow host-facing declarations use explicit C linkage; C++20 implementation
details remain behind owning interop bridges. Runtime/VM handles are move-only
owners, runtime components and callback contexts are borrowed with explicit
lifetimes, and invalid handles, bytecode, artifacts, and callback combinations
fail closed without hidden recompilation or retry. This boundary does not claim
that C++-only VJ value types form a universal C source header.

The focused checker
`scripts/checks/runtime/check_vj_c_abi_embedding_foreign_host_contract.py`
passed the unmangled symbols in the built libraries, C++20 public API headers,
VM embedding host positive/negative checks (`187/187`), and the native-tier
runtime host suite. The C ABI evidence applies to the current macOS arm64
Debug artifact; Windows exports, arbitrary foreign-thread VM access, and a
stable C source declaration set for every value type remain unclaimed.

The P0-03 aggregate evidence gate now runs
`scripts/checks/runtime/check_vj_exclusive_capability_evidence.py`. It passed
the six owning startup-image, artifact/vjapp, GC/resource, task/actor,
durable-Workflow, and C ABI checkers, plus the real VJBlog native artifact
listener gate. The evidence ledger is
`docs/design/vj-runtime-exclusive-capability-evidence-gate-2026-08-31.md`.
This closes the P0-03 exclusive-capability evidence cell on the observed
macOS arm64 Debug target only; package closure and cross-target portability
remain open.

### Native AOT startup attribution correction — 2026-08-30

With a freshly rebuilt native VJBlog API, an explicit `VJBLOG_PACKAGE_ROOT`,
and a migrated isolated runtime, the real `/health` listener reached
`native.listener.ready` in `37.195 ms` and returned HTTP 200 with the expected
JSON body. A prior multi-second trace was from the linked VM development host;
two failed probes that omitted the package root stopped in package-asset
validation and are excluded from performance evidence. This establishes a
configuration-correct native AOT smoke result only. Same-application Node
comparison, cold process-spawn-to-first-response, RSS, and startup-image
restore remain open. Formatter is an independent lane and was not run.

### Root-cause split revalidation — 2026-08-30

The current worktree was re-run with both startup modes instead of treating
them as one benchmark. The source benchmark (`vj run vjblog/api.vj`) reached a
warm ready listener in about `516.5 ms` and a cold ready listener in about
`7.05 s`; its steady mixed API sample was about `287 req/s`. In contrast, the
standalone `vj-server` process serving the same linked VJBlog artifact reached
the real `/health` endpoint in `0.212 s`. Its startup trace recorded roughly
`20.0 ms` artifact load, `0.45 ms` VM creation, `16.6 ms` module initialization,
and `4.4 ms` listener setup; the trace itself reached `listener.ready` at
`90.3 ms`.

This revalidation changes the next owner: local opcode/header/response
micro-optimizations cannot remove the source path's compile and module-graph
cost, while the packaged path's remaining gap is process/loader overhead and
module initialization. The native listener and raw-frame controls are not the
primary blocker. A V8-style startup image or equivalent pre-initialized,
versioned application image, followed by a continuous managed handler tier,
is required before claiming Node parity. `make check-vj-server-linked-vjblog`
and `make check-vjblog-native-artifact-startup` both passed; this is diagnostic
evidence, not a Node performance win claim. Formatter is independent and was
not run.

### AOT artifact versus source cold-start probe — 2026-08-30

The same real VJBlog API was measured through the explicit source and native
lanes on macOS arm64 with an isolated migrated runtime. The source lane
(`vj run vjblog/api.vj`) reached readiness in `8032.3 ms`, used about
`240.4 MiB` RSS, and served the two-request probe at `223.5 req/s`. The
prebuilt AOT lane (`vjblog/.vjbuild/api`) reached readiness in `1025.4 ms`,
used about `11.3 MiB` RSS, and served the same probe at `105.8 req/s`; all
responses were HTTP 200. A separate eight-request native probe reached
readiness in `109.9 ms` after the artifact was warm and recorded `9.93 ms`
median latency, but its `VJ_HTTP_PROFILE` output still reported
`route_plan_hits=0` and `dispatch_avg_ms=3.920` because the route plan remains
disabled by logger/CORS/error semantics. These are directional single-round
diagnostics, not a Node performance claim or a statistically sufficient
throughput comparison. They establish that source compilation is a dominant
cold-start cost and that the remaining native work is the managed request
execution graph. Formatter is independent and was not run.

### Startup-image container and direct server loader — 2026-08-30

The first startup-image implementation is now present in
`include/vj/startup_image.hpp`, `src/runtime/startup_image.cpp`, and the
production application runner. `vj build <entry.vj> --emit startup-image`
produces a versioned `.vjimg`; `vj-server` detects it and loads it without the
source compiler. The loader verifies magic, format version, runtime ABI,
payload length, header CRC32, payload CRC32, and then uses the canonical
`bc_deserialize` verifier. A real VJBlog image was built successfully and the
server reached its normal schema-readiness boundary; the isolated test root
returned the expected 503 because migration had not been run, not because the
image loader failed.

This closes only the container/loader boundary. It does not claim a V8-style
prepared heap snapshot or a speedup yet: the image currently contains linked
bytecode and still pays deserialization, VM creation, and module initializer
cost. The next implementation must add relocatable prepared state and a
deserialize-main boundary, followed by corruption/incompatibility and real
JWT/health/listener gates. Formatter remains an independent lane and was not
run.

The loader was subsequently changed to use the existing immutable backing
mapping path on POSIX hosts. `bc_deserialize_with_backing` now owns the mapped
image lifetime, so startup-image code/metadata sections avoid a second full
payload allocation. A fresh VJBlog `.vjimg` was rebuilt after the ABI change;
`vj-server` loaded it and reached `/health`, returning the expected 503 solely
because the isolated database had not been migrated. `zig build` and
`git diff --check` passed. This is a measured allocation/I/O reduction, not yet
a prepared-heap or startup-latency claim.

The initializer-index consumer was then verified against the real linked
VJBlog server with `make check-vj-server-linked-vjblog`: the unprovisioned
schema contract, listener, data-plane no-write contract, and startup trace all
passed. The trace measured artifact load at `20.279 ms`, VM creation at
`0.448 ms`, module initialization at `15.041 ms`, and listener readiness at
`480.639 ms`; two health requests returned HTTP 200. The listener figure is
process/environment-sensitive and is not treated as a benchmark win. The
change is behavior-verified, while a controlled before/after initializer-load
measurement remains open.

The VJBlog API benchmark now requires an explicit lane through
`BENCHMARK_VJBLOG_LANE=source|native`. The source lane launches
`vj run vjblog/api.vj`; the native lane launches only the prebuilt
`vjblog/.vjbuild/api` artifact and fails if that artifact is absent, so build
work cannot enter the measured interval. Reports include both `lane` and a
lane-specific runtime label. A three-request real smoke passed in each lane;
the source lane recorded about `7002 ms` cold readiness while the native lane
recorded about `111 ms`. These are smoke diagnostics, not statistically valid
Node comparisons.

### Batch route-table construction checkpoint — 2026-08-30

The generic Express route-batch builder now constructs the derived route table
once per known application group while preserving the persistent `Router`
contract. On the real VJBlog AOT artifact, application bootstrap decreased from
`77.835 ms` to `32.354 ms`, mutation registration from about `48.8 ms` to
`16.9 ms`, and native listener readiness from `81.227 ms` to `35.228 ms`.
`zig build test-express-stress` and the complete real-listener JWT gate passed.
This is a VJ improvement only; a directly equivalent Node VJBlog measurement is
still open.

### HTTP throughput checkpoint — 2026-08-30

The maintained ReleaseFast harness was rerun at 400 requests, concurrency 16,
with formatter tests excluded. On `shape`, VJ native measured about `44.1k
req/s` and `0.74 ms` mean p95 versus Node/Express at `17.2k req/s` and `1.66
ms`. On the middleware workload, VJ native measured about `45.1k req/s` and
`0.69 ms` mean p95 versus `15.7k req/s` and `2.14 ms`. These are controlled
fixture results for the native HTTP/dispatch lane; they do not prove that the
full VJBlog API beats an equivalent Node application. Native process-spawn to
first-health and trace-level listener readiness remain separate metrics.

The real VJBlog API-only lane was then run on the same host with a Debug VJ
artifact, an empty temporary run-cache directory for round one, and the same
directory reused for round two. Each round sent 15 concurrent requests at
concurrency 3 across `GET /health`, `GET /api/posts`, and `GET /api/metadata`:

| VJBlog mode | Time to readiness | Throughput | p95 latency | HTTP results | Shutdown |
|---|---:|---:|---:|---|---|
| Cold cache | 30.52 s | 94.5 req/s | 33.9 ms | 15/15 HTTP 200 | forced after 2 s |
| Warm cache | 2.34 s | 97.5 req/s | 35.5 ms | 15/15 HTTP 200 | forced after 2 s |

The cold trace rebuilt all 81 modules in about 51.4 seconds and relinked the
entry in about 3.0 seconds; the warm trace loaded the cached entry in about
1.8 seconds. This is the first real VJBlog evidence, not a Node comparison:
there is no equivalent Node/VJBlog application in this run, RSS was not
captured for the VJ process, and packaged/ReleaseFast/watch/edit modes remain
open. The raw report was emitted to `/tmp/vjblog-api-baseline.json`.

### Compiler scheduler checkpoint — 2026-08-30

The VM mid-tier promotion path now uses a VM-owned persistent pool of two
compiler workers behind the bounded four-entry ready queue. Per-promotion
thread creation has been removed; completed code is still published only by
the VM owner thread, and execution-generation/module-identity checks reject
stale results. Each bytecode module also carries a process-local runtime
identity, preventing allocator-address ABA after module replacement. The
focused generation regression passed `1/1`, the VM suite
passed `163/163`, and the native pipeline passed `275/275`. A real one-round
middleware listener also passed for Node, VJ source, VJ native, and raw-frame
controls; its source/native throughput was `12,122.6`/`18,190.8 req/s` versus
Node `8,199.3 req/s`, but this is not sufficient evidence for queue utilization,
compile overlap, or general VJBlog/Node parity. Formatter was not run.

### Lifecycle regression evidence — 2026-08-26

After the initial baseline, the shared runtime signal path was corrected and
the real VJBlog listener was rerun with one cold-cache round, three requests,
and concurrency one. All requests returned HTTP 200; SIGTERM produced
`shutdownForced: false`, exit code 0, and 131.9 ms shutdown time. The original
two-round forced-shutdown measurements remain historical baseline evidence;
the full startup and cross-runtime comparison is still open.

### Cross-runtime rerun after lifecycle and RSS fixes — 2026-08-26

The same two-round 400-request/concurrency-16 benchmark was rerun with the
current Debug artifact. RSS was sampled while each child was alive and every
runtime exited cleanly:

| Runtime | Readiness | Throughput | p95 | p99 | RSS | Shutdown |
|---|---:|---:|---:|---:|---:|---|
| Node/Express | 83-113 ms | 20.7k-21.8k req/s | 1.36-1.92 ms | 3.11-5.51 ms | 65.9-66.1 MiB | graceful |
| VJ/`vj-express` | 581-7,979 ms | 279.1-279.9 req/s | 58.3-58.6 ms | 58.7-60.4 ms | 54.7-212.9 MiB | graceful |

The VJ round-one RSS is high because it includes the first source/module
compilation process; round two is the warm-cache resident-set comparison.
These are Debug measurements and do not establish ReleaseFast or Node
competitiveness.

### Direct bytecode artifact smoke — 2026-08-26

`vj build examples/demos/hello.vj --emit bytecode --no-cache` produced a linked
`.vjbc` artifact. Running `vj run /tmp/vj-bytecode-artifact-smoke.vjbc` from a
clean `/tmp` working directory exited 0 and emitted no source parse, semantic
analysis, or module-cache phase. This proves the direct bytecode loading path,
not yet a portable VJBlog production artifact or native executable startup. The
formal clean cwd/HOME gate is now
`scripts/checks/stages/check_stage12_2_bytecode_artifact.py`; it also verifies
that an incompatible bytecode version is rejected before VM execution.

### Stage12.2 standalone bytecode-container boundary — 2026-08-31

The real `check_stage12_2_bytecode_artifact.py` gate now asserts that a
standalone `vj build --emit bytecode --no-cache` artifact is outside the
mutable development cache and that direct artifact startup writes no cache
state. The artifact runs from an isolated cwd/HOME without source/module
compilation, and an incompatible serialized version is rejected with a
non-zero status before VM execution. This closes only the P1-03
container/cache-separation definition; relocation, complete metadata, and
manifest-field corruption coverage remain open.

### Stage12.2 bytecode-container identity — 2026-08-31

The linked `.vjbc` container now carries the self-describing
`vj.application-artifact.v1` table: bytecode/runtime ABI, target, compiler
identity, entry path/function, the five-module table, four direct dependency
records, per-module source fingerprints, dependency-closure fingerprint, and
stdlib identity. The focused gate observed every field on the diamond graph,
ran the artifact from an isolated cwd/HOME without source or graph compilation,
and retained non-zero rejection evidence for an incompatible version. The
separate runtime execution-mode gate also passed VM and native artifact
source-free startup. This closes only the P1-03 metadata-inclusion item;
relocation, per-field integrity corruption coverage, and the aggregate P1-03
gate remain open.

### Stage12.2 pre-VM bytecode integrity — 2026-08-31

The linked-bytecode loader validates magic/version, serialized size, and CRC
before publishing a module or creating a VM. The focused gate passed both a
version-incompatible payload with a valid recomputed checksum and a checksum-
corrupt payload; separate JSONL traces showed no `vm.create` or
`vm.load.module` for either failure. The CLI no longer appends synthetic VM
phases after a failed artifact load. This closes only the P1-03 pre-VM
integrity item; actionable diagnostics, per-field corruption coverage, and the
aggregate P1-03 gate remain open.

### Stage12.2 actionable bytecode rejection diagnostics — 2026-08-31

The real linked-bytecode loader now reports owning failure causes through the
CLI: incompatible version diagnostics include observed/expected versions, and
checksum diagnostics include stored/computed values, with explicit messages for
truncation, size, magic, allocation, and malformed sections. The focused gate
asserted the version and checksum diagnostics plus non-zero rejection; the
runtime-mode gate retained VM and native artifact source-free startup evidence.
This closes only the P1-03 actionable-diagnostics item; per-field corruption
coverage and the aggregate P1-03 gate remain open.

### Stage12.2 direct linked-bytecode execution — 2026-08-31

The clean artifact gate now demonstrates the product boundary for
`vj run app.vjbc`: the linked bundle runs from an isolated cwd/HOME with its
source tree unavailable, produces the expected VM result, and emits no source
parse, semantic, IR, bytecode, or module-graph compilation phase. An
incompatible serialized version is rejected before VM execution; the separate
runtime-mode fixture retains source-free native artifact startup evidence.
This closes only the P1-03 direct artifact execution item; integrity-field
corruption coverage and the aggregate P1-03 gate remain open.

### Stage12.2 relocation and manifest-corruption evidence — 2026-08-31

The final P1-03 artifact gate passed on the five-module diamond graph: it
copied the linked `.vjbc` to a separate directory, removed the temporary
source tree, and ran it from a clean cwd/HOME with the expected VM result. It
then corrupted every manifest field class and every module/dependency record
in 17 independent payloads; each failed with an actionable checksum
diagnostic before `vm.create` or `vm.load.module`. This closes the complete
P1-03 prepared-bytecode artifact gate.

### Stage12.2 default cache reuse — 2026-08-31

The focused `check_stage12_2_default_cache_reuse.py` gate ran ordinary
`vj run` with no `VJ_RUN_CACHE` setting: cold execution compiled the source
and published the entry manifest, while unchanged warm execution hit the
valid cache without source parse, semantic, IR, bytecode, module-pack, or
relink phases. `VJ_RUN_CACHE=0` returned to source compilation as the negative
control, and the same five-module fixture passed VM/native parity. This closes
the P1-04 default cache-reuse item only; the remaining startup-report and
invalidation rows stay open.

### Stage12.2 cold compilation measurement — 2026-08-31

The focused `check_stage12_2_default_cache_reuse.py` gate requires the cold
default `vj run` to show source parse, semantic-analysis, and total-runtime
timings, and validates numeric duration fields for source/semantic and VM
execution phases in the JSONL startup trace. The same fixture passed the
warm-cache and explicit cache-disabled controls plus VM/native parity. This
closes only P1-04 first-run visibility/measurement; the remaining warm/edit
startup rows stay open.

### Stage12.2 warm cache compiler exclusion — 2026-08-31

The focused `check_stage12_2_default_cache_reuse.py` gate requires unchanged
warm `vj run` to show cache load plus VM execution while excluding source,
semantic, IR/bytecode, module-pack, relink, compiler-worker, dependency-level,
and module-rebuild output. The explicit cache-disabled run remains the
negative control and the fixture retains VM/native parity. This closes only
the P1-04 warm compiler-exclusion item; edit and aggregate startup-report rows
remain open.

### Stage12.2 partial-edit incremental rebuild — 2026-08-31

The focused `check_stage12_2_incremental_run_stats.py` gate edits only the
diamond leaf implementation and observes VM stats
`dirty_closure_size=1`, `rebuilt_modules=1`, `reused_modules=4`, and
`relink_result=rewritten`. It rejects Phase 3/4 whole-entry code generation
and the edited fixture passes native build/run parity. This closes only the
P1-04 partial-edit row; public-interface, invalid-cache, and aggregate
startup-report rows remain open.

### Stage12.2 five-row startup report — 2026-08-31

The aggregate `check_stage12_2_startup_report.py` gate emitted five passing
JSONL rows: cold source, warm source, leaf edit, public-interface edit, and
invalid cache. The cold row recorded source/semantic/bytecode/VM phases with
numeric durations; the warm row recorded cache load and VM execution without
compiler phases; leaf and public-interface edits recorded dirty/rebuilt/reused
counts of `1/1/4` and `5/5/2`; and the invalid row rejected a corrupted linked
artifact before VM execution and recovered through source compilation. The
leaf row also passed native build/run parity. Linked artifacts are now
deserialized at cache-validation time before reuse, closing the P1-04 startup
report gate.

### Native VJBlog artifact and JWT listener evidence — 2026-08-26

The native build path now canonicalizes the entry source path before resolving
package-local imports, and the target-matched macOS arm64 vendor archive lane
stages libsodium, cmark-gfm, RE2, and zstd under the isolated artifact root.
`vj build vjblog/api.vj --emit exe --opt 2` produced a runnable native
executable. With an explicit `VJBLOG_PACKAGE_ROOT`, a clean temporary runtime
root, and a fresh port, `/health` returned 200 and the real JWT HTTP suite
passed login, bearer session, authenticated admin reads and mutations, refresh
rotation, replay rejection, logout, and cookie-only rejection.

The complete suite now passes the JWT listener flow, including auth-failure
telemetry capture after native `println_*` was corrected to flush stdout. Native
artifact startup was then smoke-tested from a freshly staged temporary
`vjblog` package and fresh runtime root: `/health` and JWT login both returned
200. This proves clean staged-package startup, but not yet the formal ReleaseFast
or npm bundle gate. A temporary diagnostic confirmed that the 1 MiB body
guard was incorrectly treating a module-level integer const as zero on the
native path. The compiler now materializes primitive const identifiers directly;
the original const-based transport code was restored and the login request
returned 200. This is a root compiler fix, not a relaxed API limit.

### ReleaseFast and npm starter evidence — 2026-08-26

The canonical `make release-validate` lane passed on the current Darwin arm64
host. It built the `release-macos-aarch64` artifact with `ReleaseFast`, ran the
complete real JWT HTTP listener suite (including refresh replay rejection,
logout, cookie-only rejection, CORS, and authentication telemetry), and then
ran `--version`, Hello World, and basic stdlib module-import smoke tests from a
temporary unpacked bundle with a clean temporary `HOME`, `PATH`, and working
directory. The observed release identity was `v1.0.0-beta.1`.

The independent `make check-vjblog-npm-package` gate also passed. `npm pack
--dry-run` contained 84 starter source files, including the React client and
lockfile, and excluded runtime data, uploads, `node_modules`, and client build
output. The package is therefore a valid public React/VJ Express starter source
package, but it does not yet ship a prebuilt VJ runtime or a build-once API
launcher; the npm product path remains an open M18/B06 integration task.

### npm native launcher and optimizer boundary — 2026-08-26

The npm starter now owns an explicit build-once/start-directly path through
`scripts/build-api.mjs` and `scripts/start-api.mjs`. In a temporary package
containing the installed `vj-express` dependency and a freshly staged macOS
arm64 ReleaseFast bundle, `npm run build:api` successfully folded 80 import
modules into a native API executable. `npm start` then launched that executable
without invoking the compiler; with an isolated runtime root,
`GET /health` returned HTTP 200 and reported healthy application directories,
SQLite schema, seeded admin, and published-post state.

### Optimized native aggregate ABI correction — 2026-08-26

The O1/O2 route-dispatch failure was reduced to LLVM lowering: `IR_ALLOCA`
materialized VJ array locals as zero-length LLVM fixed arrays instead of opaque
`i64` runtime handles. LLVM SROA then legally rewrote the undefined zero-size
storage so multiple aggregate parameters became the last parameter. The owning
lowering now uses the canonical VJ handle type for array locals. The focused
`scripts/checks/language/check_vj_native_optimized_aggregate_abi.sh` O1/O2
regression passes, and the npm API rebuilt with O2 passes the real JWT
listener suite, including login, bearer admin reads/mutations, refresh
rotation and replay rejection, logout, cookie-only rejection, CORS, and
authentication telemetry.

This closes the observed optimized native correctness regression. It does not
close the broader Node comparison matrix or the clean-install requirement for
a published self-contained npm runtime.

### Test-lane separation — 2026-08-26

Formatter/source-corpus validation is deliberately excluded from the default
compiler/runtime aggregate. The independent `zig build test-vjfmt` step owns
the formatter contract, grammar coverage, grammar combinations, and the full
source corpus. This keeps formatter throughput and formatter-specific failures
visible without making them a prerequisite for the main runtime/product gate.

The release manifest was also corrected to include `std/jsonValue.vj` and
`std/object.vj`, which the staged package closure requires.

### Request construction hot-path checkpoint — 2026-08-26

The transport request path now uses direct JSON object getters after the
ingress object guard, avoiding repeated root-type checks for method, URI, body,
headers, and numeric connection/server ids. `dispatchRequestCore` no longer
extracts method and URI twice for request logging; it reuses the normalized
`Request` while preserving the original request-start timestamp. The W15
backend batch passed (`60 total, 61 passed, 0 failed`), the native pipeline
passed (`272/272`), and a one-round real HTTP smoke passed 30/30 for Node, VJ
source, and VJ native. Native measured `534.8 req/s` with `2.44 ms` p95;
this is a small correctness/path sample, not a stable performance claim.

The libhv pending-request queue now transfers its VJ-owned method, URI, query,
and header buffers directly to the poll ABI instead of copying each field
again at dequeue. Queue destruction retains cleanup for unconsumed requests.
Native pipeline verification remained `272/272`, and a fresh real HTTP smoke
passed 30/30 for Node, VJ source, and VJ native with normal shutdown; native
measured `536.7 req/s` and `2.47 ms` p95. This remains a small path sample,
not a stable performance claim or multi-core result.

For empty-header requests, `createRequest` now initializes header-derived
fields from defaults and performs header lookups only when the transport
object contains headers. Header-bearing requests retain cookie, host, proxy,
and forwarded-IP behavior. Native pipeline verification passed `272/272`, and
a fresh 30-request HTTP smoke passed for Node, VJ source, and VJ native with
normal shutdown; native measured `553.5 req/s` and `2.38 ms` p95. This is a
small path sample, not a stable throughput claim.

The first structured poll event path is now wired through
`_net_server_poll_value`: VM and native return a GC-managed JSON object to
Express, while the serialized `serverPoll` API remains available for existing
callers. This removes the VJ-layer event string parse before
`dispatchRequestCore`; WebSocket event shape, body staging, response reset,
and shutdown behavior remain covered by the existing paths. Native pipeline
verification passed `272/272`, and a fresh real listener smoke passed 30/30
for Node, VJ source, and VJ native with normal shutdown; native measured
`549.6 req/s` and `2.48 ms` p95. The structured path now constructs the managed
JSON object directly from the dequeued `VjPendingRequest`; it no longer calls
backend event serialization before conversion. The legacy string API retains
its serialization contract for compatibility. The transport record now carries
an explicit ABI version and ownership/staged-body flags, and consumers reject
unknown or non-owned records. Concurrency-16 scheduler ownership proof remains
open. A macOS sample of the native listener under 800 `/health` requests at
concurrency 16 showed the main thread spending most samples in
`dispatchRequestValue` and generic JSON object access/aggregate tracking,
rather than in the backend response lock. Native direct integer and boolean
JSON getters now avoid temporary VJ-value decoding for static JSON fields, and
nested static objects such as `headers` are cloned into a native JSON wrapper
without decoding every child field into VJ aggregates. Native field storage now
also skips ownership graph walks for scalar values and boxed strings, while
retaining the full walk for aggregate-like values. Empty aggregate fields also
skip the walk when they contain no nested ownership, including returned event
wrappers. The retain walk now collects aggregate roots in the same pass,
removing a second traversal for non-empty values. A fresh 400-request c16 run
measured `287.4 req/s` with `92.1 ms` p95, improving the previous `282.3 req/s`
/ `92.4 ms` p95 result. This is separate from the Express dispatch cleanup:
structured poll events now use an
explicit type narrowing cast and do not call the general `_json_as_object`
conversion again; two-round c16 measurements stayed at `282.9`/`284.1 req/s`
with about `93.2 ms` p95, so no additional throughput gain is claimed. The
dynamic ownership walker now also classifies array/object handles under one
registry lock; the mixed body/keep-alive gate still completed c1 `30/30` and
c16 `400/400`, but the c16 native measurement was `281.2 req/s` at `94.1 ms`
p95, so this lock reduction is not claimed as a throughput gain. The ownership
changes are a material improvement, but they do not close the scheduler/dispatch
performance gap.

### Execution-model correction: source VM is not V8-equivalent — 2026-08-29

The existing native-route wins must not be interpreted as proof that the VJ
source lane has reached Node/V8 execution parity. The benchmark deliberately
uses different execution contracts:

| Lane | Actual execution model | What the result proves |
| --- | --- | --- |
| Node Express | Node runtime plus V8 bytecode/JIT and libuv | The normal Node product path |
| VJ source | `vj run` loads source and dispatches each request through the VM owner loop; the native integrated route plan is not enabled | VM/source compatibility and dispatch cost |
| VJ native | A prebuilt executable with `NativeIntegratedRoutePlan`, frame/sink handlers, and direct transport commit | AOT/native route performance, not source VM performance |

The current c16/3000 evidence (`Node ~31,165 req/s`, `VJ source ~16,097
req/s`, `VJ native ~51,321 req/s`) therefore identifies a tiering gap, not a
network gap. The source lane still pays for the generic `any/object/jsonValue`
boundary, per-request `Request`/`Response` aggregate construction, generic
managed-value retention, and repeated VM callable dispatch. A local wrapper
optimization cannot remove those costs.

The next engine work is re-ordered around the missing V8-like execution
contract: persistent validated artifacts for startup, managed-value baseline
promotion with guards/deoptimization, compiler-owned frame/sink lowering for
hot ordinary route callsites, and a repeated source/AOT/Node acceptance
matrix. Until those items have independent implementation and evidence, the
project must report “native transport path ahead, source execution path
behind” and must not claim that VJ has copied Node/V8's tiered runtime.

The native-tier cache admission path was corrected on 2026-08-29. An
in-process native-tier run now bypasses both interface-only semantic packs and
persisted bytecode packs, so it receives the complete source graph and
retained IR; ordinary runs continue to use the fast published-pack path. A
fresh ReleaseFast listener returned `200` for both `/health` and
`/api/items/42` and shut down cleanly. This is a correctness prerequisite for
measuring source native tier, not a throughput claim.

Mid-tier child dispatch was corrected on 2026-08-29: known closure/direct-call
helpers try the VM native entry before generic callable dispatch whenever the
native tier is active. The focused dynamic-callee regression passed `1/1` and
ReleaseFast rebuilt successfully. This is dispatch correctness evidence, not
source throughput parity; cross-function inlining remains open.

### VM native-tier ownership checkpoint — 2026-08-26

`BCModule` now exposes an opt-in retained-IR reference. `bc_module_retain_ir`
holds the compiler IR after the compiler owner releases it, and releases that
reference with the bytecode module; serialized/deserialized artifacts remain
null and pay no retention cost. `test-bytecode` passed 44/44, including the
owner-release lifetime test. This establishes the lifetime needed for later
hot promotion, but does not yet compile retained IR into a VM-owned native
entry or install a tier automatically.

`native_jit_promote_function` now compiles a retained module and resolves a
strict native entry, verified by `native_pipeline_promotes_retained_ir_function`.
The JIT remains explicitly owned by the caller; VM-owned lifetime and automatic
promotion remain open.

The dynamic LLVM backend ABI is now version 4 and carries the same promotion
operation through the production loader. An older backend is rejected with an
explicit ABI mismatch instead of being used with a shorter function table.

The maintained Stage12.2 relink-cache gate also passes on the current artifact
layout (`reused=4`, `rebuilt=1`) after a one-module implementation edit. This
proves incremental module reuse and entry relinking, but does not yet prove the
full published-artifact identity and cross-toolchain invalidation contract.

The compiler identity sub-slice is now closed: run-cache identity uses compiler
content plus VJ/cache ABI rather than compiler path or filesystem timestamps.
The isolated gate `check_stage12_2_artifact_identity.py` passed the three required
cases—unchanged bytes reuse, timestamp-only reuse, and changed bytes rebuild.
Target identity, native dependency identity, and self-contained published
artifact startup remain open under B02.

The VJBlog launcher fast path is now verified by the self-contained
`make check-vjblog-fast-launcher` gate. It selects the canonical Debug artifact
even when ReleaseFast also exists, prepares an isolated cache, serves API
`/health` and the React client, then proves that a second launcher reuses both
the compiler-service PID and the exact linked-artifact inode/mtime/size without
invoking materialization or relinking. `VJBLOG_REBUILD=1` remains the explicit
rebuild switch; normal startup keeps its cache under
`$VJBLOG_ROOT/.vj-run-cache`.

Artifact-mode authority is
[`docs/design/vj-application-artifact-contract-2026-08-26.md`](../../design/vj-application-artifact-contract-2026-08-26.md).
It records native and linked-bytecode support and explicitly defers VM
snapshots, embedded startup state, and V8-style code caches; those are not
silently inferred from the existing `.vjbc` format.

The compiler-service contract is documented in
[`docs/design/vj-compiler-service-contract-2026-08-26.md`](../../design/vj-compiler-service-contract-2026-08-26.md).
The service passes the five-module persistent refresh gate. A clean refresh
returns `materialized=0` without changing the linked artifact; an owned-service
restart validates and consumes that artifact with `rebuilt=0`, `reused=5`, and
observed `0.081s` readiness. The real VJBlog launcher owns the service lifecycle
across two application starts and recovers after terminating the owned service.
Broader cancellation semantics remain B03 work; no startup or Node-parity claim
is inferred from this focused producer-elimination result.

## 3. Matrix

Dispatch ABI note: the Express callback shapes with two, three, and four
handler arguments now lower through fixed-arity `_call_fn2`, `_call_fn3`, and
`_call_fn4` native/VM contracts. This covers route handlers, middleware,
error-middleware, and parameter handlers; the general `_call_fn` ABI remains
for genuinely variable-arity dispatch. Native pipeline, W15 backend, and a
real mixed HTTP listener smoke passed after the change. Formatter remains an
explicit independent lane and is not part of this matrix verification.

Worker ownership note: dispatch and reflection VM bindings no longer use
process-global active-VM state; their VM pointers and dispatch diagnostics are
thread-local. This removes one cross-worker overwrite hazard, but does not yet
prove that an Express `App` graph, closures, GC roots, or `HttpResponseWriter`
can execute on multiple VM workers. The scheduler/worker design remains open.

Router and dispatch hot-path note: canonical uppercase methods from the HTTP
transport now skip the per-request uppercase allocation in route matching,
request dispatch, response HEAD detection, error responses, and CORS
preflight checks; manually constructed mixed-case methods still normalize
exactly as before. This is a local allocation reduction and is not yet a
measured throughput claim. Formatter remains an explicit independent lane.

Owner-thread poll note: the libhv backend now batches up to `16` pending HTTP
requests into a thread-local per-server cache, amortizing queue-lock and ABI
dequeue overhead without moving VJ execution or response completion to worker
threads. Stop drains cached writers safely. This passed the W15 batch and a
real c16 listener smoke (`120/120`, keep-alive reuse `105`, graceful
shutdown), but the one-round native result (`606.4 req/s`) stayed within the
prior `~600-610 req/s` noise band; scheduler and multi-worker scaling remain
open.

### Validated frame call-target checkpoint — 2026-08-27

Native exact routes validate the frame/sink handler ABI during immutable route
plan construction and use a direct call entry during request execution. The
checked dispatcher remains available as the fallback boundary. Real GET and
POST frame routes remain green and native pipeline verification passed
`273/273`; this reduces repeated dispatch validation but is not a throughput
credit or competitiveness closure.

Structured event construction note: the structured poll path now builds
scalar fields and the nested `headers` object directly in one yyjson mutable
document, removing temporary child documents and repeated deep copies while
preserving the parent-owned lifetime contract. Native pipeline passed
`272/272`, W15 passed, and the real c16 listener smoke completed `120/120`
with keep-alive reuse `105` and graceful shutdown. The one-round native sample
was `615.7 req/s`; this is regression/allocation evidence only, not a stable
throughput claim. Formatter remains an explicit independent lane.

Router hot-path note: linear route scans now defer callable-name and base-URL
metadata lookup until after method and path matching succeeds, removing work
from rejected candidates without changing route selection semantics. W15 and
`zig build` passed; a real c16 mixed listener completed `120/120` with
keep-alive reuse `105` and graceful shutdown. The one-round native sample was
`623.5 req/s`, recorded as regression evidence rather than a stable throughput
claim. Formatter remains an explicit independent lane.

Transport-header note: request construction now reads the lowercase header
names guaranteed by the libhv boundary directly, while public manually-built
request objects retain their case-insensitive fallback. The follow-up c16
smoke remained correct (`120/120`, keep-alive reuse `105`, graceful shutdown);
the `605.0 req/s` native sample is within measurement noise and is not a
throughput-win claim.

Benchmark coverage correction (2026-08-27): the canonical three-way HTTP
benchmark still uses the legacy `Request`/`Response` fixture in
`benchmarks/http/vjExpressBenchmarkServer.vj`. It does not execute the newer
raw `RequestFrame`/`ResponseSink` handler fixture. Therefore the current
throughput rows are valid evidence for the dynamic-object path only; frame/sink
work must receive a separate like-for-like Node comparison before it can be
credited with improving VJ competitiveness.

The first dedicated raw-frame comparison is now real but not competitive: at
20 alternating GET/POST requests and concurrency 4, Node reached `8,492.9
req/s` and VJ native frame/sink reached `808.5 req/s`; readiness was `58.1 ms`
versus `447.6 ms`. This closes only the measurement gap, not the performance
claim. The raw-frame execution path remains open for direct sink writes,
string-slice ownership, and owner-scheduling fusion.

After removing typed-request materialization from the raw path, the c16/100
follow-up reached `16,181.2 req/s` for Node and `9,218.9 req/s` for VJ native;
keep-alive reuse was `85/85` and shutdown was clean. The corresponding legacy
dynamic-object lane was `9,883.9 req/s` versus `3,392.8 req/s`. This is targeted
raw-path evidence only; repeated rounds, broader payloads, and startup closure
remain open.

| ID | Area | Required outcome | Evidence gate | Status |
|---|---|---|---|---|
| VJ-ENG-M01 | Benchmark truth | A reproducible Node/Express and VJ/Express benchmark harness measures cold start, warm start, time-to-listen, memory, throughput, p50/p95/p99 latency, and shutdown | `run_node_vj_http_benchmark.sh` now measures Node, VJ source, and build-once/run-many VJ native executable with explicit native `--opt` (default O2), p50/p95/p99, throughput, RSS, readiness, and shutdown fields. `BENCHMARK_CONCURRENCIES` runs c1/c16/c64 or another declared list through one build and emits grouped means/minima/maxima; the singular variable remains available for focused runs. Native rounds retain startup trace events and `runtimeTimeToListenerMs`, separating VJ-internal time-to-listen from outer process observation. Full statistically sufficient rounds, cold-filesystem/packaged runs, and broader workload coverage remain required | [ ] |
| VJ-ENG-M02 | Startup phase model | Compiler, cache load, VM initialization, runtime initialization, and listener time are separately measured | `VJ_STARTUP_TRACE_FILE` records source, semantic-image hydration, installed-pack materialization, split-image load, cache load, dependency/entry VM load, dependency initialization, execution, and real listener phases; native artifacts record their separate process/runtime/listener lifecycle. The gate rejects cold or warm split-image startup that re-enters aggregate linking. The semantic pack authenticates producer file identity and compile-input content: an unchanged installation avoids rereading the 98 MiB Debug core, while relocation triggers one full comparison. Entry-only installed-pack planning reduced the observed planning slice from `48.0 ms` to `1.17 ms`; table-driven, format-compatible CRC32 reduced dependency-image deserialization from `16.1 ms` to `3.23 ms`. An isolated Debug 54-dependency sample completed semantic analysis in `49.6 ms`, entry materialization in `10.2 ms`, and reached the listener in `106.7 ms`; warm image loading was `3.39 ms` and listener readiness `21.2 ms`. After isolating `test-vm` from the production artifact root, a two-round controlled diagnostic measured Node readiness at `61.5/58.1 ms`, VJ source at `109.4/110.6 ms`, and the same VJ native binary at `1046.6/84.7 ms` while its internal listener trace remained `3.18/2.20 ms`. The raw native lane's corresponding `524.0/55.0 ms` split identifies a first-use macOS artifact/file/signature/page-cache component outside the runtime trace. A new ReleaseFast single-file server embeds the network backend in the application runtime and bypasses first-listen `dlopen`; a five-round real linked VJBlog probe reached listener readiness in `18.5–21.6 ms`, with artifact load `~4.9 ms` and module load `~3.7 ms` in every round, while `/health` returned 200. These are diagnostic samples rather than randomized Node/VJ comparison rounds. Pre-main attribution, semantic snapshot hydration, and repeated controlled rounds remain open | [ ] |
| VJ-ENG-M03 | Build/run separation | `vj build` produces a runnable application artifact; `vj run` remains an explicit development path | Native artifact smoke test from a clean directory | [x] |
| VJ-ENG-M04 | Native artifact startup | VJBlog API starts without parsing or compiling its VJ source at process startup | Time-to-listen gate on the correctness-first npm artifact | [x] |
| VJ-ENG-M05 | Bytecode artifact startup | A portable precompiled VJ bytecode/application bundle can start without rebuilding the module graph or skipping dependency initialization | Cache ABI 22 loads an authenticated application entry image plus the installed 54-dependency aggregate directly. Project-local dependencies remain separate executable images, are ordered from the complete import and re-export graph, and initialize after the installed aggregate but before the explicitly selected entry. The 2026-08-28 re-export reproduction proved both cold materialization and a subsequent cache hit. Cold/warm trace gates reject linker phases; complete-install relocation and real listener execution pass | [x] |
| VJ-ENG-M06 | Cache identity | Unchanged toolchain and source do not invalidate application artifacts because of incidental file timestamps | Cache ABI 22 binds logical module source/compiler-core/export-API/dependency-API/bytecode content plus the entry/dependency image layout. The 2026-08-28 stale-reexport reproduction proved that selecting only the adjacent core library did not bind CLI-owned codegen/runtime changes. Compiler identity and content fingerprint now compose both the launcher and adjacent project-owned core library; a change to either invalidates cached bytecode. Unchanged installations use exact composite file identity while relocation performs content authentication. Split images retain exact dependency source identities, and the cache gates cover relocation, corruption, changed source/compiler, and warm dependency-image invalidation | [x] |
| VJ-ENG-M07 | Compiler daemon | Development mode reuses a persistent compiler/module service instead of starting a full compiler pipeline per process | Real VJBlog repeated-start/recovery gate plus Stage12.2 edit/reload benchmark; 2026-08-31 rerun observed service PID and linked-artifact reuse across the second API+React launch, unchanged artifact identity, stale-identity replacement, and recovery after owned service termination; the edit/reload run measured initial `0.542s`, leaf `0.333s`, clean `0.000s`, and restart `0.197s`, proving context reuse on one service. The contract also records owner `quit`/EOF shutdown, binary/backend identity replacement, exact source-root mismatch replacement that terminates the stale same-binary service, dedicated startup split with daemon `2.936s`, prewarmed VM backend/frontend `3.853/4.193s`, native artifact backend/frontend `1.262/1.592s`, native startup service-free, and ten unchanged launches retaining one PID and artifact identity; cancellation closure remains open | [x] |
| VJ-ENG-M08 | VM execution tiers | VJ has a measured baseline interpreter and a production tiering strategy for hot functions | NDVJ-10 validates bytecode CFG/stack merges and emits W^X arm64/x86_64 code without LLVM. Constants, locals, return, guarded integer addition/subtraction/comparisons, branches, backedges, exact bytecode-PC checkpoints, resumable guard deoptimization, indexed `BC_CALL_W`, guarded dynamic tier-to-tier `BC_CALL`, a narrow synchronous-native fast call, GC-rooted shared string constants, canonical ordinary-function bridging, guarded integer-leaf inlining, and binding-guarded native-wrapper forwarding are implemented. Untiered closures and await-capable task activations deopt before the call; tests prove no duplicate native side effects. The final combined VM slice passes `132/132` in macOS Debug, macOS ReleaseFast, and Linux x86_64 ReleaseFast. The post-checkpoint 15-pair leaf result remains `731.108 ms` interpreter versus `536.520 ms` baseline (`1.382x` paired median). Eliminating `S_NEW` as a rejection reason did not establish an Express throughput gain. A sustained real-listener sample captured 3,631 of 3,723 main-thread samples under `vj_vm_invoke_native_tier_impl`, with the dominant stack recursively crossing baseline call helpers back into `vj_interpret`. Cumulative telemetry later refined that diagnosis: real VJBlog had little sustained deoptimization but many baseline child activations, and guarded native forwarding removed about `70.7%` of sampled child executions in the focused trace. Continuous general managed-value regions, exception/debugger/profiler parity, Linux listener evidence, and a stable cross-runtime product win remain open | [ ] |
| VJ-ENG-M09 | Native/JIT code quality | Hot VJ functions can reach a real in-process native tier without making cold startup worse | `test_native_pipeline_executes_in_process_jit_entry` and `native_pipeline_promotes_retained_ir_function` prove explicit native execution and retained-IR promotion. `make check-vj-native-tier-promotion` observes the scalar `hotValue` fixture scheduled and promoted at exactly 1,000 calls, plus `managedValue` rejected at the same threshold with `managed_return_type`; a focused sample compiled in `9.118 ms` and recorded about `552,387 calls/s` over the steady 100,000-call sample. This does not prove product-tier coverage. The latest valid c16/3000 three-round shape measured Node Express at `37,803.2 req/s`, VJ source Express at `17,240.3 req/s`, and VJ native Express at `51,836.2 req/s`. The remaining source gap is about `2.19x`, not the older approximately eightfold result. Shared receiver-shape and call-target feedback now drive exact function/closure identity guards; ordinary `FUNCTION` values reuse canonical module closures without caller deopt. Cumulative tier telemetry showed that real VJBlog had little sustained deoptimization but 96,615 sampled child executions. A symbolic, binding-guarded native-forwarding plan now removes exact parameter-preserving VJ wrappers without function-name special cases. Mechanism tracing recorded 60,509 forwarded calls and only 28,309 child executions. A trace-free nine-pair VJBlog A/B reported `1.1442x` median throughput and `0.8197` median p95 ratio, the first repeatable product-level benefit from closing machine-code islands. Per-callsite telemetry then exposed a separate tier-controller defect: the native-entry ABI's six-argument limit suppressed baseline hotness for wide VJ functions. The fixed real listener changed `dispatchMatchedRouteCore` from no tier events and `64/0` misses/hits to 32 sampled executions with no deopt and `17/47` misses/hits. Its trace-free nine-pair throughput ratio was only `0.9899x` (`0.9999x` warm-only), so no product-performance credit is assigned. Canonical closure metadata/environment separation, all three capture modes, baseline-frame capture closing, and stack-relocation safety now pass `135/135` in macOS Debug and ReleaseFast. Experimental closure tiering compiles the two Express middleware-chain functions and the captured lambda with zero deoptimizations, but its combined nine-pair throughput ratio is `0.9331x`; it remains opt-in and receives no product credit. This exposes the next architecture owner: tier profitability and direct machine-code call/managed-value fast paths. Installed mid-tier code, randomized Node control, Linux VM rerun, and Linux real-listener acceptance remain open | [ ] |
| VJ-ENG-M10 | Runtime memory | Startup and steady-state memory are measured and bounded against Node baseline | `VJ_VM_STATS_FILE` now records and gates positive `process_rss_bytes`, alongside heap/allocation/GC fields; the native-tier cold/hot benchmark captures these resources per fixture and exposes the native RSS cost. Public allocation observation now remains balanced across VM-owned heaps, no-current-VM inspection, auxiliary buffers, and concurrent teardown (`test-cpp20-runtime`: `7658/7658`). Fixed-workload Node comparison, pause/memory budgets, and true steady-state sampling remain required | [ ] |
| VJ-ENG-M11 | HTTP event engine | libhv-backed `std.net` has event-loop, keep-alive, concurrency, body, and response behavior benchmarked against Node HTTP | Native sampling found repeated full request-header materialization on ingress; transport header names are normalized at the boundary and `createRequest` now uses a lowercase-only accessor while public manual-object lookup retains its fallback. Direct native calls now skip argument-root scopes for statically primitive/string-only calls while retaining them for aggregate-capable arguments; the common two-argument route callback uses fixed-arity `_call_fn2` instead of the variadic boundary. Eligible literal, body-field, and one terminal-parameter ordinary handlers now lower to frame/sink sidecars with real-listener parity and a checked aggregate fallback. The c16/200 profile is decisive: public aggregate dispatch averaged `0.512 ms` with 8,328 boxed values over 201 requests, while the shared-listener frame/sink lane averaged `0.002 ms` with 22 boxed values. The owner-local frame is fast; the ordinary handler boundary is not. Request-local allocation regions and a Node-style owner-loop/worker topology remain open | [ ] |
| VJ-ENG-M12 | HTTP performance | VJ HTTP p95/p99 latency and throughput meet or exceed the Node baseline for the reference workloads | The latest valid c16/3000 three-round shape measured Node Express at `37,803.2 req/s`, VJ source Express at `17,240.3 req/s`, VJ native Express at `51,836.2 req/s`, Node raw at `53,827.2 req/s`, and VJ raw at `60,654.0 req/s`. This rules out listener/transport throughput as the primary blocker and isolates an approximately `2.19x` source-execution gap. The older c16/4200 result remains historical evidence, not the current baseline. Receiver-shape and dynamic call-target feedback reach guarded mid-tier graph nodes, and one capture-free integer-leaf dynamic-call shape now reaches guarded executable inlining. Continuous optimized handler regions, general managed-value/call specialization, repeated middleware/JSON workloads, randomized cold/warm/steady-state rounds, and release-hardware stability remain open | [ ] |
| VJ-ENG-M13 | Router engine | Router matching is indexed/specialized and avoids unnecessary dynamic dispatch on hot paths | Route matrix, profile, and latency gate | [ ] |
| VJ-ENG-M14 | Middleware engine | Middleware chains have predictable allocation and call overhead | Middleware microbenchmarks and API workload proof | [ ] |
| VJ-ENG-M15 | JSON/body path | JSON, multipart, headers, and response serialization have native fast paths with security parity | Inbound HTTP headers are normalized at the transport boundary; native JSON string getters avoid temporary child wrappers, and `createRequest` avoids materializing all header keys for transport events. `objectKeyCount` avoids temporary key arrays for empty response headers. Native call lowering avoids root-scope allocation for primitive/string-only arguments, preserving aggregate rooting for `Any`/array/struct values. JSON wrappers without VJ-side dynamic fields now serialize their owned yyjson tree directly; dynamic-field wrappers retain clone-and-merge semantics. The c16 profile now rules out response transport as the dominant cost (`0.007-0.009 ms` reply average) and attributes the remaining ordinary-handler cost to managed Request/Response fields plus generic JSON/stdlib calls. Production needs source-compatible ordinary-handler lowering to a fixed frame representation, a direct typed JSON response builder, multipart coverage, and complete security-parity benchmarking | [ ] |
| VJ-ENG-M16 | Express product surface | VJ Express covers the maintained Express-style application contract without compatibility shims | API contract, examples, and conformance suite | [ ] |
| VJ-ENG-M17 | VJBlog fast path | `make vjblog-dev-full` does not rebuild native artifacts by default when a valid artifact exists; fast API and React startup are explicit | `check_vjblog_fast_launcher.py` warm API/React readiness gate | [x] |
| VJ-ENG-M18 | Production release path | npm/release bundle contains a prebuilt or build-once API startup path with documented platform limits | Clean install and real listener gate | [ ] |
| VJ-ENG-M19 | Observability | Users can see which phase is slow without debug logging or guesswork | Stable startup telemetry contract | [ ] |
| VJ-ENG-M20 | Competitiveness closure | VJ wins the declared startup and HTTP workloads without regressions in correctness or security | Final cross-runtime report and GA gate | [ ] |

Current M09 acceptance supersedes the earlier Linux-rerun wording in the row:
the combined closure/upvalue VM slice passes `135/135` in macOS Debug, macOS
ReleaseFast, and Linux x86_64 ReleaseFast. Linux real-listener acceptance is
still open.

The managed-array checkpoint supersedes the `135/135` macOS count. Guarded
arm64/x86_64 `A_GET` and `A_SET` machine paths now preserve exact pre-mutation
deoptimization. macOS Debug and ReleaseFast pass `136/136`. A default-product
nine-pair VJBlog A/B, with closure tiering disabled, measured `1.0417x` median
throughput and `1.0712x` warm-only, with seven of nine pairs improving. The
experimental closure tier remains rejected at `0.9447x` median throughput even
after this improvement. The x86_64 fast path passes an exact W^X executable
reproduction after correcting tag/payload mask handling; the complete Linux
x86_64 VM rerun remains open because the Rosetta-hosted Zig build stopped
making progress. Linux listener and unrestricted randomized Node/VJ acceptance
remain open. No cross-runtime score changes from this checkpoint.
| VJ-ENG-M21 | Async/event-loop contract | VJ has explicit event-loop scheduling, non-blocking I/O, fairness, cancellation, timeout, and backpressure semantics | Event-loop lag, starvation, abort, and overload tests | [ ] |
| VJ-ENG-M22 | Worker pool and CPU isolation | Expensive or blocking work can be isolated from request scheduling with a measured worker-pool contract | CPU-bound versus I/O-bound benchmark and saturation test | [ ] |
| VJ-ENG-M23 | Multi-core scaling | VJ has a documented process/worker scaling model and proves graceful startup, readiness, shutdown, and load distribution | Multi-core scaling report with failure and shutdown evidence | [ ] |
| VJ-ENG-M24 | HTTP streaming and backpressure | Request/response streaming, chunked transfer, keep-alive, abort, timeout, size limits, and write backpressure are correct and bounded | Protocol conformance plus slow-client/slow-consumer tests | [ ] |
| VJ-ENG-M25 | Snapshot and embedded artifact | VJ can load an explicitly defined embedded/precompiled application artifact and, if supported, serialized startup state with safe target invalidation | Clean-machine artifact and same-target cold-start report | [ ] |
| VJ-ENG-M26 | Runtime diagnostics | CPU profile, allocation/GC, event-loop lag, startup phases, and request timing can be collected without changing workload semantics | Repeatable diagnostic artifact and overhead budget | [ ] |
| VJ-ENG-M27 | Express ecosystem boundary | VJ Express compatibility is stated per maintained API and middleware class; unsupported Node behavior is explicit rather than implied | Conformance catalog, negative tests, and compatibility report | [ ] |

### Root-cause checkpoint — 2026-08-27

Release native generation no longer emits the runtime introspection frame and
local-store calls unless `--debug` is enabled. `zig build` and the native
pipeline passed (`272/272`), with the formatter lane intentionally excluded.
On the same real c16 HTTP workload, Node measured `8,149.1 req/s`, VJ source
`553.5 req/s`, and VJ native `879.5 req/s`; request correctness, keep-alive
reuse (`105`), and graceful shutdown passed. This is a measured improvement
over the previous `623.5 req/s` sample, not a competitiveness closure. The
remaining gap is attributed to the VJ dynamic-value/aggregate ownership and
generic callable boundaries on the handler path, plus the fact that current
VM native promotion excludes parameterized `Request`/`Response` handlers and
the HTTP executor remains single-owner. M11/M12/M21-M23/M26 remain open.

The follow-up monomorphic handle/call-target cache slice now avoids repeated
global handle-set validation and repeated fixed-call target/signature cache
scans on a worker thread, while retaining checked misses and cleanup
invalidation. A fresh c16 run measured VJ native `864.1 req/s` versus Node
`10,103.0 req/s`; the result is within the previous native range and is not a
throughput-win claim. The full Node-derived architecture mapping is maintained
in `docs/plan/vj-node-derived-runtime-architecture-2026-08-27.md`; the next
implementation gates are shape-checked field loads, parameterized native
handlers, request arenas, and multi-owner scheduling.

The route call-site slice now exposes `tryCall2Direct` for statically known VJ
function values and retains checked dispatch for closures, native callables,
and malformed values. A fresh real c16 run measured Node `8,827.9 req/s`, VJ
source `553.1 req/s`, and VJ native `877.0 req/s`; keep-alive reuse was `105`
and shutdown was graceful. This is correctness and ABI evidence only; it does
not close M11/M12 or establish a stable throughput gain. Native pipeline
passed `272/272`; W15 reported `0 failed` (`60 total, 61 passed`, with one
historical stress-runner skip). Formatter remains an independent lane and was
not run.

The native dynamic-object field path now has shape-versioned hash/length
metadata and a four-entry monomorphic field cache, with version invalidation on
field-name mutation. A fresh c16 run measured Node `8,959.4 req/s`, VJ source
`575.3 req/s`, and VJ native `887.9 req/s`; correctness, keep-alive reuse
(`105`), and graceful shutdown passed. The result remains within the prior
native range and is not a throughput-win claim. It confirms that field-name
lookup is a secondary cost; request aggregate lifetime/ownership, parameterized
native handlers, and multi-owner scheduling remain open.

The first request-scope ownership boundary is wired around native Express
dispatch. It tracks request-created dynamic arrays/objects and boxed JSON/arrays
and reclaims only values not present in returned, stored, argument, or async
root sets; VM calls are no-ops. A real c16 run completed 120/120 requests,
keep-alive reuse `105`, and graceful shutdown, measuring native `817.9 req/s`
versus Node `9,627.6 req/s`. This proves lifecycle safety for the exercised
workload but is not a throughput gain; multi-request escape stress and a true
arena allocator remain open.

### R1 frame evidence correction — 2026-08-27

The owner-local `RequestFrame`/`ResponseSink` contract is implemented and
exercised by the C++20 lifecycle tests, but it is not a completed HTTP fast
path. A sequential profiled 100-request/concurrency-16 comparison measured
native lazy dispatch at `0.852 ms` and no-lazy dispatch at `0.864 ms`; reply
phases were equivalent and both runs were graceful. An unprofiled pair varied
from `517.9` to `913.9 req/s`, so that spread is recorded as scheduling noise,
not as a loader regression or a performance win. The managed Request/Response
graph and fixed handler ABI remain the owning M11/M12 work.

## 4. Competitive definition

“Surpass Node.js” must be reported per workload, not as an unqualified slogan.
The release target is:

- packaged VJ application time-to-listen is no slower than the Node baseline
  and has a separately recorded stretch target to beat it by 2x;
- VJ API p95 and p99 latency are no worse than the Node baseline on the same
  workload;
- at least one declared workload has VJ throughput at least 1.25x the Node
  baseline, with no correctness, security, or memory-budget regression;
- the declared workload set includes I/O-bound, CPU-bound, streaming, error,
  and concurrent/multi-core cases rather than a single hello-world endpoint;
- development cold-start, warm-start, and source-edit reload are reported
  separately from packaged production startup.

If a target is not measured on both runtimes, it remains open rather than being
described as achieved.

### Fixed-slot frame storage checkpoint — 2026-08-27

### Optimization propagation checkpoint — 2026-08-27

The ReleaseFast comparison exposed a baseline defect rather than a framework
win: the Zig build invoked `vj build src/runtime/nativeLinkEntry.vj --emit obj`
without forwarding its own optimization mode, so the prebuilt native stdlib
was emitted at VJ `O0` even from a ReleaseFast artifact. The build graph now
maps Zig `Debug`, `ReleaseSmall`, `ReleaseSafe`, and `ReleaseFast` to VJ
`--opt 0`, `1`, `2`, and `3` respectively. A ReleaseFast build log confirms
`Opt: O3` for `libvj_stdlib_native.o`.

The same two-round, 400-request/concurrency-16 real listener benchmark then
measured Node `14,638.6/14,880.4 req/s`, VJ source `3,810.9/4,896.6 req/s`,
and VJ native `3,648.7/3,296.5 req/s`. Native p95 latency was `6.76/7.30 ms`
versus Node `1.83/1.87 ms`; all paths completed successfully with keep-alive
reuse and graceful shutdown. Relative to the earlier O0 native samples near
`900-1,000 req/s`, this confirms optimization propagation was a primary root
cause. It does not close competitiveness: the optimized VJ native path is
still below Node and the remaining gap is now attributable to the managed
Request/Response execution graph, generic handler ABI, single-owner scheduling,
and missing feedback-directed hot-path tiering. The raw report is retained at
`/tmp/vj-node-http-releasefast.json`.

The corresponding ReleaseFast profile measured `ingress_avg_ms=0.070`,
`dispatch_avg_ms=0.262`, and `reply_avg_ms=0.010` over 401 requests. The
native listener achieved `3,111.4 req/s` in that profiled round, while Node
achieved `15,768.4 req/s`. This separates the remaining gap from socket write
cost: the VJ request execution interval is short, but all requests still pass
through one VJ owner loop and its serialized queue/dispatch boundary. The next
scaling task is therefore per-worker ownership and scheduling, not another
response or route micro-optimization.

The native HTTP RequestFrame now uses fixed 19-slot arrays for field values,
ownership, and lazy state; ordinary dynamic objects remain vector-backed. A
matched real listener sample at 100 requests/concurrency 16 measured
`957.1 req/s` with the fixed frame and `939.8 req/s` without lazy materialization,
with p95 latency `22.99 ms` and `22.80 ms` respectively. Both paths completed
100/100 requests, reused 85 keep-alive connections, and shut down gracefully.
The one-round difference is not treated as a performance win; parameterized
handler ABI, direct response commit, and multi-owner scheduling remain open.

The native typed route path also reuses the ingress RequestFrame and bound
Response for direct parameterless routes without route middleware. Two-round
samples varied between `991.98` and `895.01 req/s` with reuse and `953.21` and
`895.68 req/s` in the no-lazy comparison, so no throughput gain is claimed.
This closes a real route-lifecycle path, not the parameterized handler ABI or
the multi-owner event-loop design.

## 5. Non-negotiable architecture decisions

- `vj run` is a development execution path, not the only application runtime.
- Production VJ applications must load a precompiled native or bytecode
  artifact; they must not compile the full source graph on every start.
- Compiler caches must be content/toolchain based and portable by contract;
  incidental timestamps may not cause avoidable full rebuilds.
- Native HTTP transport and VJ-level routing must be benchmarked separately so
  framework overhead cannot be hidden inside transport claims.
- Event-loop scheduling, worker-pool isolation, backpressure, cancellation,
  and multi-core scaling are first-class contracts, not inferred from a
  throughput number.
- VJ must distinguish ordinary source startup from optional snapshot/embedded
  artifact startup; each artifact mode has an explicit target and invalidation
  contract.
- All optimizations require VM/native parity, security regression coverage, and
  a reproducible benchmark artifact.

### Native worker-loop experiment — 2026-08-27

The first worker benchmark was invalid because it used a stale ReleaseFast
artifact; after rebuilding, `VJ_NATIVE_WORKERS=4` entered the shared-runtime
loop and produced `socket hang up` under real concurrency-16 load. A
single-worker run completed successfully, while the multi-worker path did not
meet the ownership contract. The implementation is now safety-gated: more than
one shared-runtime worker is rejected and the normal owner loop is used.
M21-M23 remain open pending isolated per-worker runtime/process ownership,
cancellation, overload, failure, and repeated stress evidence.

### Request-local handle ownership checkpoint — 2026-08-27

The native runtime now keeps request-created dynamic handles in a thread-local
registry and promotes them to the process-global root index only at an escape
boundary. The native pipeline remained green at `273/273`; a two-round real
ReleaseFast listener run measured VJ native `3,650.5/3,772.5 req/s` against
Node `14,891.2/16,572.9 req/s`. This is an ownership/lock-path correction,
not a throughput claim; boxed objects, allocator traffic, and the full
Request/Response graph remain open.

### Concurrency ceiling checkpoint — 2026-08-27

Fresh ReleaseFast real-listener runs using the same workload measured VJ
native at `3,563-4,433 req/s` for c1, `5,301-5,411 req/s` for c16, and
`5,224-5,408 req/s` for c64. Node measured `6,092-6,500`, `14,678-16,441`,
and `15,259-16,194 req/s` in the same cases. VJ's throughput plateaus after
c16, proving that single-owner scheduling and shared runtime ownership are now
the dominant competitive gap. Per-worker isolated runtime contexts and
explicit distribution are promoted to the next implementation priority.

The process API audit also found that VJ's current argv-only `std.process`
surface has no IPC channel, listener-handle transfer, worker lifecycle events,
or supervisor contract. Consequently, independent child processes are not yet
evidence of a Node-cluster equivalent; the IPC/ownership contract is a
prerequisite for M21-M23.

### Boxed-object local ownership checkpoint — 2026-08-27

Request-owned arrays and JSON wrappers now remain in a worker-local registry;
payload type lookup checks that registry before the process registry, and
escaped values are promoted at persistent-root or request-end root boundaries.
The C++20 wrapper suite passed `3295/3295` and the native pipeline passed
`273/273`. A fresh ReleaseFast real-listener run with 400 requests and
concurrency 16 measured Node `14,678.0-16,441.1 req/s` and VJ native
`5,301.5-5,410.8 req/s`. This is a confirmed ownership-path improvement over
the preceding `3,650.5-3,772.5 req/s` sample, but VJ remains roughly one-third
of Node. The remaining gap is therefore not explained by the boxed registry
alone; fixed handler ABI, managed Request/Response elimination, and isolated
per-worker runtime ownership remain open.

### Framed ProcessChannel and VM/native contract checkpoint — 2026-08-27

The POSIX process substrate now provides a shared framed channel implementation
used by both native and VM process owners. `std.process` exposes
`spawnChannel`, `sendFrame`, `receiveFrame`, and `hasChannel`; both execution
paths use the same four-byte big-endian framing, bounded 1 MiB payload,
partial-I/O, timeout, EOF, and descriptor-ownership rules. The VM fixture and
ReleaseFast native fixture both complete the same `/bin/cat` round-trip, and
`zig build test-native-process-channel` passes against the production
native-link archive. This closes the IPC substrate and API-parity slice only;
independent runtime contexts, listener transfer, supervisor restart/failure
semantics, and multi-core scaling remain open for M21-M23.

### Two-event-loop boundary audit — 2026-08-27

The libhv backend currently runs with one server thread and copies each request
into a mutex/CV-protected `PendingReq` queue before the VJ owner polls it. This
adds a transport-to-runtime queue boundary and request/header copies before
handler execution. It is the current integrated-listener architecture gap
against Node's event-loop callback ownership. A higher libhv thread count alone
is not an acceptance fix; the required item is an isolated VJ owner loop with
direct readiness-to-frame-to-response ownership, plus a checked queued fallback.

For linked VM applications, the framework-side interpreted poll loop has now
been replaced by a native VM-owner reactor. The queue remains the deliberate
transport-to-VM boundary, but dequeue, closure invocation, task pumping, and
microtask checkpoints are owned by one `VjVM` thread. The real linked-VJBlog
gate requires the `reactor.vm_owner` trace event before accepting listener
readiness. Direct frame/sink callback delivery and isolated multi-VM workers
remain open and must not be inferred from this single-owner result.

### Integrated native owner-loop checkpoint — 2026-08-27

`VJ_NATIVE_INTEGRATED=1` now transfers callback-owned requests directly from
the libhv listener callback to one native VJ owner, bypassing the queued
`PendingReq` dequeue. A real mixed c16 run completed `120/120` responses with
keep-alive reuse `105/120` and clean native shutdown. This closes only the
single-owner transport experiment; fixed frame/sink ABI, isolated worker heaps,
supervision, and stable multi-round throughput evidence remain open.

### Callback body ownership checkpoint — 2026-08-27

Callback-owned request bodies are now embedded directly in the structured
event; the global staged-body table remains only for queued compatibility
records. The native integrated c16 two-round result was `5,260.2` and
`5,247.7 req/s`, with no stable improvement over the earlier range. The body
table is therefore not the dominant competitive bottleneck; generic dispatch,
dynamic allocation, and single-owner runtime scheduling remain the active
implementation targets.

### Request-local string ownership checkpoint — 2026-08-27

Native boxed strings are now registered in the active request-local registry,
with promotion at an explicit escape boundary. Native pipeline coverage remains
green at `273/273`; the dedicated runtime-string regression was added but its
target remains link-blocked by pre-existing missing async/promise symbols in
the current dirty link set. It receives no acceptance credit until that target
links and executes.

### Exact-route hash-index checkpoint — 2026-08-27

The native exact-route plan now uses an immutable method/path hash index with
first-registration precedence, wildcard lookup, and explicit HEAD-to-GET
fallback. A real native listener passed GET, POST, and HEAD requests after the
change. This improves the route lookup shape but is not a performance credit;
parameterized routes, middleware specialization, worker isolation, and stable
Node comparison remain open.

### Frame request-data checkpoint — 2026-08-27

The explicit native frame/sink route now reads method, normalized path,
case-insensitive headers, and request body, and commits directly through the
libhv response sink. A real native listener fixture verified GET and POST exact
routes (`200 OK`, Host header, empty and `hello-vj` bodies). C++20 runtime tests
passed `3210/3210`; native pipeline passed `273/273`; no formatter execution
is required. This is correctness/ABI evidence only: JSON, middleware,
parameterized routes, worker isolation, and stable throughput comparison remain
open.

### Pattern-precedence guard checkpoint — 2026-08-27

The native exact-route plan now enforces the first pattern-route boundary. It
does not use a later exact hash hit when an earlier parameter, wildcard, or
regex route may claim the request; the canonical matcher retains that region's
registration-order semantics. Existing real native listener checks remain
green, with no throughput credit assigned.

### Direct response ownership checkpoint — 2026-08-27

The integrated libhv callback now carries its borrowed response context and
writer through `VjPendingRequest::backend_opaque`; the native frame/sink
response commits directly without the compatibility connection maps or server
mutex. A macOS arm64 c16/200 raw comparison completed with strict GET/POST
bodies, keep-alive reuse `185/185`, and graceful shutdown: Node
`25,536.8 req/s`, VJ native `33,400.1 req/s`. The same run's legacy
Express-shaped lane measured Node `12,569.3 req/s` and VJ native `465.3
req/s`. This proves the transport and fixed frame/sink ABI are no longer the
dominant gap; ordinary Express `Request`/`Response` compatibility still pays
dynamic object, serialization, and generic-handler costs, so M11/M12/M15 stay
open.

The native pipeline gate now explicitly depends on installation and platform
normalization of `libnet_backend.a`, preventing stale ABI archives. Native
pipeline `273/273`, C++20 runtime `3460/3460`, and `git diff --check` pass.

### Bounded request-local allocation reuse checkpoint — 2026-08-27

The native request scope now has a fixed-capacity, per-thread reuse pool for
fully released small dynamic arrays and objects. It is deliberately not a
shared global allocator and not a substitute for promotion: request-end root
checks remain authoritative, so stored/returned/argument/async escapes stay in
the persistent registry and never become reusable. The pool resets aggregate
ownership, owned field names, lazy state, and frame metadata before a pair is
made available again; its 32-array/32-object bounds and size caps prevent one
unusual request from becoming retained worker memory.

The route-plan-disabled ReleaseFast ordinary-handler benchmark completed 300
mixed requests at c16 with 285 keep-alive reuses. Telemetry observed 1,100
arrays and 2,500 objects reclaimed/recycled, followed by 1,098 and 2,497
reuses respectively, with zero promotions and zero escapes. Native VJ was
7,551.2 req/s and Node Express 14,386.6 req/s in this one diagnostic round.
This closes the first bounded-nursery correctness increment under M11/M15, but
does not establish a general performance claim: repeated c1/c16/c64, escaping
aggregate cases, direct typed JSON construction, and owner-loop/worker
topology remain open.

### Persistent-global aggregate ownership checkpoint — 2026-08-27

Native module-global aggregate assignment now has an explicit ownership ABI.
LLVM global stores for aggregate-capable types call `vj_native_global_store`;
the runtime promotes the complete reachable request graph, records dynamic
handles and boxed descendants as stored roots, swaps ownership for repeated
assignment, and releases global roots during process teardown. This fixes the
corruption previously hidden by request leaks, including a dynamic string
array whose child strings were being recycled into request-field names.

The independent `check-native-request-scope-global-escape` gate passes against
a real ReleaseFast listener: boxed JSON and dynamic string arrays remain exact
after intervening requests, while profile telemetry confirms boxed promotion
and array escape. The non-escaping c16/300 aggregate regression remains clean
at zero promotions/escapes with 1,100 arrays and 2,500 objects reclaimed; its
single-round native result was 7,919.9 req/s against Node Express 15,667.5
req/s. M11/M15 remain open for repeated matrices, typed response construction,
and worker isolation.

### Compiler-owned JSON shape-plan checkpoint — 2026-08-27

The ordinary native compiler now lowers a strictly proven synchronous JSON
object region to one immutable field descriptor array and executes it directly
against the borrowed request frame and response sink. Supported string sources
are literals, parsed body fields, a matching terminal parameter, query-stripped
path, and constant-name headers. Dynamic keys, unsupported values, async,
middleware, reflection, escapes, and mismatched parameter names retain the
public aggregate path. The route planner now supports verified terminal
parameter sidecars for the route's actual HTTP method instead of restricting
them to GET, while retaining HEAD-to-GET behavior.

The independent real-listener `check-native-http-json-shape-plan` gate passes
normal and negative body/header cases, observes the combined POST parameter
route as `frame=1`, and proves that a mismatched parameter lookup stays on the
fallback path. This is direct progress on M12/M15, but both remain open until
the generalized shape has repeated c1/c16/c64 multi-workload throughput,
latency, fallback, and security evidence.

### Repeated shape and transparent middleware checkpoint — 2026-08-28

The three-round, 800-request c1/c16/c64 stable-shape matrix now measures VJ
native at `16,487.4 / 38,055.2 / 36,548.7 req/s` and Node Express at
`11,956.7 / 26,088.8 / 24,843.5 req/s`, with lower VJ p99 means at all three
concurrencies. This closes the repeated concurrency proof for the current
three-route JSON shape only; M12 remains open for broader workloads.

The new middleware workload found a language/runtime correctness defect before
performance work: VM fixed-arity dynamic dispatch always invoked targets with
two arguments even after copying three or four. It now forwards the actual
arity, and the callback-arity VJ regression executes again. The same workload
also showed that the route planner's blanket rejection of non-empty global
middleware erased all shape-plan gains: VJ native was approximately
`1.24k req/s` at every tested concurrency before correction.

The compiler and route planner now share one strict transparent-middleware
plan for a synchronous, capture-free, exact `next()` body. A chain is elided
only when every entry proves that shape; observable route middleware retains
the aggregate continuation path. The corrected repeated middleware matrix
measured VJ native at `17,184.3 / 36,147.3 / 59,108.2 req/s`, versus Node
Express at `11,584.7 / 22,078.8 / 22,878.2 req/s`. The focused real-listener
gate proves positive plan selection and negative fallback behavior. M12/M15
remain open for stateful, conditional, async, error, mounted-router, and
streaming middleware plus larger multi-workload stability and security gates.

### General execution-model diagnosis — 2026-08-28

A paired ReleaseFast c16/600 diagnostic now separates the compiler-owned route
plan from the general framework path. The planned lane measured VJ at
`40,427.6 req/s` versus Node Express at `19,158.5 req/s`; disabling the route
plan measured VJ at `9,264.3 req/s` versus Node at `17,928.9 req/s`.
`VJ_HTTP_PROFILE=1` recorded approximately `0.001 ms` dispatch for the planned
lane and `0.064 ms` for the general lane. The general lane destroyed 25,797
boxed values, 2,200 arrays, and 5,000 objects over 600 requests.

This changes the next M11/M12/M15 implementation priority. The transport and
frame/sink ABI are already competitive for proven shapes; the general
Express path still rebuilds request aggregates, continuation closures, and
managed ownership graphs. The next closure unit is one owner-local request
context plus a frame-native middleware decision machine covering continue,
respond, error, and pending. Observable middleware must not be implemented as
independent response-shape exceptions.

The benchmark's fixed-order startup result is also not closure evidence. An
isolated ten-process probe reached a real native `/health` 200 in a 7.05 ms
mean and Node in 51.51 ms, while the combined harness had reported native
readiness between 374 and 958 ms despite a 1.5-3.4 ms internal listener trace.
M01/M02 remain open for isolated randomized startup rounds and explicit
spawn/listener/first-response boundaries.

### Shared-context middleware decision checkpoint — 2026-08-28

The first frame-native middleware state machine is now real rather than a
transparent-middleware elision. The compiler emits typed sidecars for exact
synchronous continuation, text response, and synchronous HTTP error handlers.
The route plan preserves app/route registration order, executes them on the
same request frame as the terminal handler, and materializes the public
aggregate only for the checked compatibility path. A runtime ownership defect
that dispatched a planned aggregate handler twice has also been removed.

The real-listener gate proves `continue`, `responded`, `error`, route order,
and unsupported-shape fallback. ReleaseFast `test-native-pipeline` passes all
`273/273` tests. A one-round c16/600 diagnostic measured VJ native middleware
at `27,132.2 req/s` versus Node Express at `17,480.7 req/s`, with `0.002 ms`
average native dispatch and no request-scope boxed/array/object destruction.
This advances M11/M12/M15 but does not close them: conditional continuation,
Promise rejection/`pending`, mounted routers, parameters, streaming, abort,
slow readers, repeated workloads, and security gates remain required.

The diagnostic also separates two startup products. The compiled native
listener reached `native.listener.ready` in `3.244 ms`; the source-development
lane required `2,778.6 ms` to become HTTP-ready and delivered only
`3,715.0 req/s`. The native middleware result does not erase that developer
experience gap. M01/M02/M20 therefore retain persistent artifact loading,
dependency/code caches, source edit invalidation, randomized process startup,
and packaged startup as their next evidence units.

### Entry-first source startup and cache-identity checkpoint — 2026-08-28

An isolated cold/warm audit showed that VJ's persisted linked-bytecode cache
already skips parsing, semantic analysis, IR, and bytecode generation on a
valid hit. The old cold process synchronously built all 28 per-module artifacts
and reached HTTP readiness in `2,442.3 ms`; the warm process loaded the linked
entry in `5.80 ms` and reached readiness in `55.2 ms`.

Ordinary non-watch `run` now treats the linked entry as the current process's
execution artifact and the per-module graph as watch-owned incremental state.
The same isolated middleware fixture reached readiness in `1,073.6 ms` cold
and `53.6 ms` warm after the change. This advances M01/M02/M05/M06 but leaves
them open: the cold sample still spent about `210 ms` in semantics, `587 ms` in
whole-entry IR, and `225 ms` in bytecode generation. A versioned precompiled
stdlib/compiler snapshot or module pack is the next Node-derived unit.

A same-host root-cause replay on `testModListenSurface.vj` then measured the
source lane at `1,040.3 ms` to completion: semantic analysis was `207.5 ms`,
whole-entry IR was `576.1 ms`, and bytecode generation was `235.3 ms`. Running
the linked `.vjbc` for the same 29-module Express closure reached
`listener.ready` in `32.8 ms`. Compiler work therefore accounts for about 97%
of the measured source-startup elapsed time; VM creation, module loading, and
listener setup are not the dominant remaining gap.

This evidence also tightens the required artifact contract. The existing
`libvj_stdlib_native.o` removes native link work but cannot satisfy source-mode
import typing. A bytecode-only stdlib bundle would still require source parsing
and semantic publication of exported functions, structs, interfaces, generics,
and dependency APIs. The next artifact must therefore ship all three coupled
layers: a relocatable semantic interface, executable bytecode, and the ordered
dependency/module-initializer graph. Identity must use logical module IDs plus
source content, VJ/cache ABI, compiler/runtime bytes, and target-sensitive
native dependencies; absolute installation paths cannot be artifact identity.

The first compiler-side snapshot slice now exists. A relocatable global
semantic-interface image restores the 54-module stdlib/VJ Express type and
symbol graph before entry analysis and validates every current source-content
fingerprint before publishing modules. A fresh Debug Express sample loaded the
image in `40.83 ms` and completed entry semantics in `52.21 ms`; the same
diagnostic source-backed dependency path was about `624 ms`. The artifact lane
then reused all 54 dependency bytecode modules and rebuilt only the entry. The
remaining cold bottleneck is the per-module bytecode reread/relink stage, so
M02/M05 stay open until those modules ship as one validated aggregate input.

Run-cache ABI 16 now verifies source-content fingerprints. The gate writes a
same-size replacement, restores its exact mtime, and proves stale bytecode is
not reused. It also verifies cold entry-first phases, warm compiler-phase
elision, and VM/native startup trace schemas. During that work, duplicate
startup-trace global state between the native-link static archive and
`libvj_core` was removed: native artifacts and CLI/VM now have distinct,
single-owner trace implementations. ReleaseFast build, W15 backend (`0
failed`), and native pipeline (`273/273`) pass; formatter is not part of the
lane.

### Baseline cross-function continuity checkpoint — 2026-08-28

The real source-Express trace now distinguishes compilation coverage from
continuous tier execution. Full `LOG_NOT` truthiness and direct guarded
`O_GET` removed large rejection buckets, but throughput remained roughly
unchanged while more compiled functions deoptimized. A semantic audit then
found that baseline generic equality was incorrectly specialized as
integer-only machine comparison. `BC_CMP_EQ` and `BC_CMP_NE` now retain generic
VJ value equality through a narrow baseline builtin instead of deoptimizing on
ordinary null, string, floating-point, and object comparisons.

The VM suite passes `97/97` on macOS arm64 and `97/97` in the Linux x86_64
container. In a three-round ReleaseFast c16/300
diagnostic, VJ source measured `6,245.5 req/s` against Node Express at
`16,381.1 req/s`; the adjacent pre-correction VJ mean was `5,344.7 req/s`.
Trace evidence is stronger than the small sample throughput: first
deoptimizations dropped from 93 to 45 across three processes and completed
baseline executions rose from 282 to 321. Opcode-aware deopt tracing then
attributed every remaining first deoptimization in one process to
`guard_failure_call`. M08/M09/M12 remain open. The next owner is stable callsite
feedback and cross-function execution that preserves the baseline caller
frame, followed by Linux x86_64 and repeated c1/c16/c64 evidence. Formatter is
not part of this lane.

### Baseline frame-reservation and long-run correction — 2026-08-28

The next wall-time sample disproved another local metric assumption. After
`BC_O_SET`, `BC_TYPE_IS`, cold-edge `BC_THROW`, and `BC_A_GET` support, the
three-process trace contained 363 compiled and 363 executed functions, no
deoptimizations, and only three `unsupported_store_global` rejections. The
c16/300 source mean was still only `7,666.9 req/s`. Near-zero rejection is
therefore not equivalent to a continuous or cheap compiled call graph.

The sustained listener sample attributed the largest flat cost to repeated
`vj_stack_push` calls performed while constructing every baseline child frame.
The runtime now reserves the complete frame with one capacity check and bulk
initialization, initializes each callee slot once, and bypasses the higher
native-tier polling controller for an already-installed baseline callee only
when the native tier is disabled. The latter guard preserves native-tier
feedback and promotion semantics. VM regression passes `106/106` on macOS
arm64 and `106/106` in the Linux x86_64 container after rebuilding from clean
CAF and Zig caches.

A post-reservation sustained `/health` sample measured `18,799.4 req/s`; top
stack samples in `vj_stack_push` fell from 315 to 22. This is diagnostic
evidence for the frame-cost correction, not the cross-runtime acceptance
number. A longer three-round c16/3000 shape run measured Node Express at
`37,876.1 req/s`, VJ source Express at `12,459.6 req/s`, VJ native Express at
`51,747.8 req/s`, Node raw frame at `54,258.7 req/s`, and VJ native raw frame at
`59,331.0 req/s`. The long run supersedes c16/300 samples for throughput
decisions: transport and native Express are competitive on this fixture, while
the source VM remains approximately three times slower than Node Express.
M08/M09/M12 remain open. The next measured owners are a true lightweight
baseline-to-baseline child-frame ABI and stable global binding slots; isolated
opcode count is no longer an accepted task selector. Formatter remains outside
this lane.

### Global binding and allocation-ownership checkpoint — 2026-08-28

Generation-checked global binding slots now replace repeated name hashing for
interpreter and baseline loads and stores. A global-table resize increments the
generation, so stale slots are resolved again before use. Baseline
`STORE_GLOBAL` is no longer a rejection. The remaining three rejections across
the three-process trace are `unsupported_closure_new`, with 363 compiled and
363 completed baseline executions and no deoptimizations.

The first baseline child-entry API can execute from the published caller frame,
but its adjacent c16/3000 means moved only from `15,079.9` to `15,140.7 req/s`.
That difference is noise and receives no performance credit. The complete
lightweight child-frame ABI remains open because the runtime still pushes a
full `VjCallFrame`, switches generic VM state, and crosses boxed/shared builtin
boundaries.

A five-second wall-time sample exposed a deeper allocation owner: every GC
object was inserted into and erased from a node-allocating
`std::unordered_set<const VjObj*>` solely to support exact pointer-membership
checks. It has been replaced by a contiguous open-addressed index that retains
lookup-before-dereference safety. Deletion-heavy workloads rebuild tombstones
in place rather than expanding the table. The VM suite, including a focused
2,048-object growth-and-collection regression, passes `108/108` on macOS arm64
and Linux x86_64.

The latest valid three-round ReleaseFast c16/3000 shape measured Node Express
at `37,803.2`, VJ source Express at `17,240.3`, VJ native Express at `51,836.2`,
Node raw frame at `53,827.2`, and VJ raw frame at `60,654.0 req/s`. The source
lane improved by about 13.9% from the immediate pre-index `15,140.7` result,
but remains about 2.19 times slower than Node Express. Native VJ remains ahead
of Node Express in this fixture, so transport and Express routing are not the
primary remaining owner. M08/M09/M12 stay open. The next architecture owners
are per-VM page/young-generation allocation, a complete cheap compiled-call
ABI, and an optimizing tier driven by type and callsite feedback. Formatter is
not part of this lane.

### VM-owned page heap and default baseline correction — 2026-08-28

The allocator audit found a correctness prerequisite before performance work
could continue. Managed objects and byte accounting were process-global, so
destroying one VM could release objects still owned by another VM. A focused
two-VM regression failed before the change and now proves isolated ownership
and accounting. VM destruction and collection operate only on the owning VM.

Small managed objects now use VM-owned, 64 KiB aligned bump pages. Exact object
starts are recorded in a page-local bitmap, while an open-addressed index
registers pages rather than every small object. Address-to-page masking plus
the exact-start bitmap preserves lookup-before-dereference safety without the
previous per-object hash insertion. Objects larger than 4 KiB and externally
allocated objects retain the exact-pointer index. The focused page test
allocates 2,048 strings, observes fewer than 32 page acquisitions, no
additional object-hash registrations, and page release after collection.

The comparison harness also exposed a product-policy defect: the baseline tier
was disabled unless the parent shell happened to export
`VJ_VM_BASELINE_TIER=1`. A clean run therefore measured only `5,864.5 req/s`,
while an inherited enabled shell produced the earlier approximately 17k
figures. Baseline execution is now enabled by default and can be explicitly
disabled with `VJ_VM_BASELINE_TIER=0`; the benchmark sets and records the tier
state for both VJ lanes instead of inheriting it silently.

The final-code three-round ReleaseFast c16/3000 result is Node Express
`36,748.9`, VJ source Express `18,428.7`, VJ native Express `48,259.1`, Node raw
frame `48,758.9`, and VJ raw frame `55,839.8 req/s`. Relative to the immediate
pre-page valid source result of `16,781.6 req/s`, source throughput improved
about 9.8%; VJ source remains about 1.99 times slower than Node Express. The
aligned-page follow-up moved source only 1.6% from the adjacent `18,144.3`
result, which is noise and receives no separate throughput credit. VM
regression passes `110/110` on macOS arm64 and Linux x86_64. Post-change
saturated sampling no longer selects object registration as a leading owner;
the leading engine costs are `baseline_call_value`, `baseline_tier_invoke`,
global-binding resolution, and remaining interpreter bridges. M08/M09/M12
remain open. Formatter remains outside this lane and was not run.

### Lightweight compiled calls and stable global cells — 2026-08-28

Baseline-to-baseline calls no longer publish a duplicate interpreter
`VjCallFrame` on the successful machine-code path. A VM-owned lightweight
frame chain now carries exact slot windows, closure roots, module ownership,
and parent linkage. Value-stack growth relocates every active lightweight
frame, and GC marks direct-call closures. Generic frames are materialized only
when a machine guard deoptimizes into the interpreter. A three-level compiled
call regression proves nested returns preserve each frame's slot window and
records zero generic child-frame publications. Runtime-error stack walking now
walks this lightweight chain before the generic interpreter stack and removes
the duplicate materialized frame. A focused nested-stack regression preserves
the inner-to-outer function order. VM regression passes `112/112` on macOS
arm64 and Linux x86_64.

The real listener initially exposed two stale slot-window restorations that
unit tests had not covered: closure and synchronous-native return paths copied
the outer interpreter frame's slots into the active lightweight child. Both
owners were removed; the relocation mechanism is now the sole slot-pointer
owner. A real c16 mixed listener run then completed `3000/3000` requests.

Global values now live in VM-lifetime stable cells. Hash-table growth rehashes
name-to-cell entries without moving values, and baseline load/store hits read
or write the cached cell directly without generation re-resolution. The
growth regression proves one cell survives rehash and remains coherent with
the host global API.

Neither slice receives isolated throughput credit. The clean three-round
ReleaseFast c16/3000 call-frame result was VJ source `18,422.2 req/s`; after
stable global cells it was `18,397.6 req/s`. Both are measurement-equivalent
to the preceding `18,428.7 req/s`. Fresh sampling still selects the shared
baseline call/builtin boundary rather than frame push/pop or global hashing as
the dominant engine owner. The next task is direct compiled metadata and
feedback-directed optimization, not another cache or allocator tweak.

The benchmark harness now rejects an occupied port before starting a measured
process. This closes the stale-listener race that previously allowed a child
which failed `bind()` to measure an unrelated old listener. Formatter remains
independent and was not run.

### Middleware control revalidation — 2026-08-30

The corrected two-round c8 middleware control measured Node Express at about
`17.5k req/s`, VJ source at `2.1k req/s`, and VJ native at `39.4k req/s`, with all
requests and response-body assertions passing. This separates the owners:
the native frame/route path is competitive on the synthetic middleware shape,
while the VM/source path still pays the generic managed-call and tagged-value
boundary. The original `10.3 s` native application-ready result was traced to
the benchmark's extra bare TCP readiness probe and is invalid as runtime
startup evidence. With the probe removed, the two-round native lane reached
application readiness in about `541 ms` with a `2.9 ms` listener trace;
native pre-main/process startup attribution remains open. This is synthetic
middleware evidence, not a VJBlog or general Node-parity claim. Formatter is
independent and was not run.

### Feedback-vector slot lookup — 2026-08-30

Runtime operation feedback now resolves each bytecode site through an
owner-local offset-to-slot table, while retaining stable inspection order and
the existing shape, target, miss, and deoptimization metadata. This follows
V8's indexed feedback-vector model and removes linear site discovery from the
recording path. VM feedback/tiering passed `161/161`; native pipeline passed
`275/275`. The continuous managed Express region remains open, so this is
runtime infrastructure evidence rather than Node-parity credit. Formatter is
independent and was not run.

### Route-plan middleware target binding — 2026-08-30

Eligible fixed pointer-only middleware targets are now validated once while
the immutable route plan is built. The request path invokes that cached target;
closures, frame handlers, variadic/error middleware, and validation misses keep
the checked dispatcher. Latest native pipeline verification passed `275/275`;
the rebuilt AOT VJBlog listener reached `168.8 req/s`, p50 `47.16 ms`, p95
`50.35 ms`, with `80/80` HTTP 200 responses at concurrency 8. This is a small
boundary improvement, not Node-parity credit. Formatter is independent and
was not run.

### Call-site feedback and monomorphic dispatch checkpoint — 2026-08-28

Every compiled `BC_CALL` and `BC_CALL_W` now owns mutable call-site metadata
instead of passing only an argument count through the generated-code ABI. The
metadata records direct targets, observed closure or synchronous-native
targets, hit/miss counts, and monomorphic-to-polymorphic transitions. Stable
direct closures and monomorphic dynamic targets bypass the generic value-call
dispatcher; a changed target transitions to polymorphic state and retains the
generic correctness path. Cached closures, functions, and native callables are
visited as VM GC roots. Baseline frame offsets used by generated machine code
are now guarded by compile-time ABI assertions after the first implementation
exposed that inserting metadata into the middle of `VjBaselineFrame` silently
shifted hard-coded offsets.

Focused RED/GREEN coverage proves direct and dynamic monomorphic hits, safe
polymorphic target replacement without stale dispatch, synchronous-native
single execution, and native-cache liveness across GC. VM regression passes
`113/113` on macOS arm64 and Linux x86_64; `make check-vj-baseline-tier`,
`zig build`, and the ReleaseFast build pass.

A five-round same-binary c16/3000 diagnostic comparison keeps all code and
workload constant and changes only `VJ_VM_BASELINE_CALL_FEEDBACK`. Disabled VJ
source throughput was `18,931.5 req/s` (range `17,979.6..19,208.0`); enabled
throughput was `19,491.8 req/s` (range `19,348.6..19,575.6`), a `2.96%` mean
gain. Node Express was effectively unchanged at `37,590.5` versus
`37,615.9 req/s`. The gain validates call-target feedback but does not close
M08, M09, or M12: VJ source remains about `1.93x` slower than Node Express.

Post-change sampling selects `baseline_tier_invoke` as the largest remaining
engine-owned flat cost, ahead of the now-reduced generic value-call path. The
root boundary is repeated child-activation construction and tier crossing for
every compiled function call, followed by boxed managed operations and shared
builtin/native transitions. The next slice must build a feedback-driven
optimizing tier that can compile a hot cross-function region, specialize
managed values, inline stable calls, and deopt from explicit metadata. Another
isolated cache or allocator tweak is not accepted as closure evidence.
Formatter remains outside this lane and was not run.

The first child-activation-plan prerequisite now snapshots a validated target's
module, installed baseline code, slot/local counts, and bytecode entry at the
call site. Target or code replacement invalidates and rebuilds the plan; the
VM validates identity before using it, and deoptimization still materializes
the same interpreter frame. Direct and dynamic tests prove that hot calls
actually consume the plan. This is metadata for a future optimizing tier, not
the tier itself.

A same-version five-round c16/3000 opt-out comparison deliberately tested
whether avoiding definition and frame-size lookup was the root cost. Raw means
were `18,871.8` without plans and `19,371.0 req/s` with plans, but the disabled
group contained a `17,310.7 req/s` first-round outlier. Excluding each run's
first round produced `19,262.1` versus `19,295.1 req/s`, only `+0.17%`.
Therefore the activation plan receives no throughput credit. The experiment
falsifies metadata lookup as the owner and tightens the next requirement:
inline the stable call so the child activation and tier boundary do not exist
on the optimized path.

### Guarded leaf inlining and backedge OSR checkpoint — 2026-08-28

The first cross-function optimizing slice now recognizes an exact same-module,
closure-free integer leaf with one add or subtract result. A direct `BC_CALL_W`
site emits the guarded operation into its caller, commits the replacement stack
shape only after both value tags, arithmetic overflow, and 48-bit payload
representability succeed, and otherwise resumes the original call bytecode
without mutating its arguments. Focused coverage proves the inlined path
publishes no child activation and that a wide integer deoptimizes at the exact
caller PC. On a workload whose caller was already hot, enabling this slice
reduced baseline median runtime from `456.226` to `429.723 ms` (`5.81%` lower).
The same-binary listener A/B moved by only `-0.31%` after first-round exclusion,
so this slice receives no Express throughput credit.

That falsification exposed the larger root cause. Baseline promotion observed
only function invocations. A `main` function containing a two-million-iteration
loop is invoked once, so the hottest region stayed in the interpreter forever
regardless of call-site inlining. The interpreter now accounts for every taken
unconditional and conditional backward branch. At the hot threshold it
compiles the current function and enters a loop-header-specific baseline stub
using the live interpreter locals and operand stack. Machine success returns
through the ordinary defer, upvalue-close, frame-pop, module-restore, and result
publication path. Guard failure restores the exact bytecode PC and stack depth;
a 1,024-backedge retry budget prevents immediate OSR/deopt thrashing.

RED/GREEN tests prove first-invocation OSR, exact wide-number deoptimization,
single-deopt backoff, and taken conditional-backedge entry. macOS arm64 VM
acceptance and Linux x86_64 container acceptance both pass `117/117`. The
previously non-responsive source workload now
measures interpreter median `2249.973 ms` versus OSR baseline `47.052 ms`, with
a paired median speedup of `40.78x` over five alternating runs. This is a
long-loop engine result, not a claim that VJ Express has surpassed Node:
managed-value specialization, escape analysis, higher-tier deoptimization
metadata, startup/module loading, and real-listener acceptance remain separate
open dimensions. Formatter remains independent and was not run.

The final three-round ReleaseFast c16/3000 macOS listener check keeps the
engine-loop result separate from request-path evidence. Node Express measured
`33,608.7 req/s` with `84.1 ms` mean readiness; VJ source Express measured
`17,339.0 req/s` with `168.8 ms` readiness. VJ native Express measured
`43,980.4 req/s` with `2.60 ms` internal listener time, while VJ raw native
measured `56,866.1 req/s` versus Node raw `42,422.5 req/s`. Source Express
therefore remains about `1.94x` slower than Node Express despite OSR. Native
and raw results again falsify transport as the owner; managed boxed execution,
shared builtin boundaries, higher-tier specialization, and cold module loading
remain selected. Linux real-listener acceptance remains open.

### Lazy runtime feedback-vector checkpoint — 2026-08-28

The post-OSR architecture audit found that VJ's historical PGO component was
owned by the optional code-generation bundle and was never connected to VM
execution or baseline tiering. Reusing it directly would invert the runtime to
codegen dependency and also exposed a global `VjFunctionProfile` name collision
with the debugger profiler. No compatibility alias or codegen dependency was
added. Runtime feedback now has a separate VM-owned lifecycle and vocabulary.

The manager is allocated lazily only when one function reaches its eighth
invocation. Calls one through seven allocate no feedback state. During the
remaining interpreter warmup before the existing baseline threshold of 32,
completed binary operations record three independent representation streams:
left operand, right operand, and result. Each stream transitions through
uninitialized, monomorphic, polymorphic, and megamorphic states and keeps its
dominant observations ordered. The function retains a stable feedback identity
for the future mid-tier graph builder; the manager releases all vectors at the
VM lifecycle boundary.

The focused RED/GREEN contract executes real `BC_I_ADD` bytecode, proves the
manager is absent after seven calls, observes exactly 24 monomorphic integer
samples before compilation, and then proves the thirty-second call installs
baseline code. VM acceptance passes `118/118` on macOS arm64 and Linux x86_64.
This is feedback collection, not an optimizing tier and not a throughput win.
Field-shape feedback, warmup call-target feedback, SSA/CFG graph construction,
representation selection, exact optimizing-tier frame state, escape analysis,
and listener A/B evidence remain open. Formatter remains independent and was
not run.

### Feedback-consuming SSA seed checkpoint — 2026-08-28

The first mid-tier graph slice now consumes the VM-owned feedback vector rather
than inspecting source syntax or baseline call-site caches. For the accepted
single-basic-block bytecode surface, it creates stable SSA node identities,
explicit inputs, value representations, and interpreter frame-state values
that retain both their producing node and the representation needed for later
materialization.

The real `load_local_0; const_i8 1; i_add; return` feedback fixture produces a
tagged parameter, an unboxed `int64` constant, a checked parameter conversion,
an unboxed `Int64Add`, a box only at the tagged return boundary, and a return.
Both the type check and overflow-capable add point to the exact pre-operation
bytecode offset with one local and both original operand-stack values. A cold
profile for the same bytecode instead produces `TaggedAdd` and no integer
check/add nodes; missing feedback is therefore not treated as type proof.

Unsupported bytecode rejects graph construction explicitly. This is not yet a
complete CFG or executable tier: branch blocks, predecessor/successor edges,
liveness, loop phis, graph optimization, machine-code lowering, installation,
and deoptimization execution remain open. VM acceptance passes `118/118` on
macOS arm64 and Linux x86_64. Formatter remains independent and was not run.

### Acyclic CFG and merge-phi checkpoint — 2026-08-28

Mid-tier construction is now split into instruction/CFG discovery followed by
SSA state construction. Jump targets must name exact instruction boundaries.
Each block exposes bytecode bounds, ordered predecessors/successors, and owned
node IDs. Conditional branches retain the pre-pop interpreter frame, while
each successor receives the post-pop abstract state.

The focused diamond fixture builds four blocks. Its true and false arms each
produce a different unboxed integer constant, and the merge block receives an
`int64` stack phi with inputs ordered by predecessor. A second fixture proves
that unequal predecessor stack heights reject the graph as invalid bytecode.
The builder also rejects every backward/self edge as unsupported: processing
entry before its backedge would otherwise create a plausible-looking but
incorrect graph without loop-header phis.

This closes acyclic branch/merge structure only. Loop-header discovery,
provisional phis, fixed-point state propagation, liveness, critical-edge
handling, executable lowering, and deoptimization remain open. VM acceptance
passes `121/121` in macOS Debug, macOS ReleaseFast, and Linux x86_64. Formatter
remains independent and was not run.

### Module-identity stale-result guard checkpoint — 2026-08-30

Async mid-tier publication now requires both the scheduling execution generation
and the original `BCModule*` identity to match. A completed worker result from a
reset or module replacement is discarded on the owner thread. VM tests passed
`161/161`; explicit forced worker-completion regression coverage remains open.
Formatter remains independent and was not run.

### Real VJBlog route-plan admission audit — 2026-08-30

An isolated native VJBlog run with `VJ_NATIVE_INTEGRATED=1`,
`VJ_NATIVE_ROUTE_PLAN=1`, and route-plan debug confirmed that both `/health`
and `/api/posts` hit the native route plan, but both were admitted as
`frame=0`. The plan removed route scanning, while the handlers still use the
ordinary `Request/Response` ABI and typed request/response materialization.
The run returned `10/10` HTTP 200 responses and shut down gracefully; native
dispatch averaged `0.802 ms` and reply transport `0.018 ms`. This is direct
evidence that route-plan lookup is not the remaining Node gap. The next owner
is generic handler frame/sink sidecar admission or a continuous managed typed
call region. Formatter remains independent and was not run.

### Request-local boxed-string nursery experiment — 2026-08-30 — rejected

This experiment was rolled back. Reusing short-lived `VjString` storage in the
request pool caused a native composite-object regression, so it did not satisfy
the ownership/semantic contract. It must not be counted as an implemented
optimization or as Node-parity evidence. The remaining measured owner is still
the managed request region: frame-to-handler calls, boxed value/object
materialization, and request-scope lifetime/teardown. Formatter remains
independent and was not run.

### Fair VJBlog endpoint control correction — 2026-08-30

The Node control was audited against the VJBlog `/api/posts` implementation.
Its prepared SQLite query now selects the same 13-column summary result shape as
the optimized VJ repository; both emit the same public summary. On a fresh
isolated runtime, 100 requests at concurrency 1 measured Node at `5422 req/s`,
p95 `0.347 ms`, and VJ native at `1089 req/s`, p95 `1.100 ms`. Both returned
HTTP 200 for all requests and shut down gracefully.

The result changes the diagnosis: listener startup is no longer the gap, and
SQLite is not the dominant gap (`VJ_DB_PROFILE=1` measured `2.520 ms` of
connection time and `0.735 ms` of query time across the run). The remaining
owner is the managed VJ request path: frame-to-handler calls, remaining boxed
value/object materialization, and request-scope lifetime/teardown. Directly
materializing the summary shape improved VJ native from `1036` to `1089 req/s`,
but did not close the gap. Formatter remains independent and was not run.

### Native integrated server owner-context cache — 2026-08-30

The integrated listener now resolves immutable transport headers and logging
policy once when its owner context is created. Request callbacks reuse those
native values instead of performing dynamic app-field reads and string
unboxing on every request. This is a generic server-state optimization, not a
VJBlog-specific cache. `zig build` passed; an isolated A/B performance credit
is still pending.

### VJBlog precompiled artifact startup boundary — 2026-08-30

After rebuilding the API and migration executables, the real artifact startup
gate passed: the API reached `/health`, reported a ready schema, emitted no
compiler or module-cache phase, and exited cleanly after `SIGTERM`. This
confirms the precompiled artifact path is compiler-free at runtime. It does
not make the source runner's cold materialization disappear and does not yet
constitute a V8-style startup snapshot; those remain separate artifact and
source development lanes.

### Native VJBlog response-sidecar pool and startup trace — 2026-08-30

The integrated response lazy object now uses an owner-local reusable sidecar
pool. A sidecar is recycled only from the lazy object's destroy callback, so
the change preserves escaped `Response` lifetime semantics and removes one
`new/delete` pair from the common synchronous request path. `zig build` passed.

The real ReleaseFast benchmark still reached the listener in about `40 ms`,
but cold source startup was `3756.7 ms`; the startup trace attributes roughly
`3013 ms` to module-pack compilation and roughly `6487 ms` of aggregate worker
time to module-pack IR work. The trace confirms two separate gaps: steady-state
managed Request/Response execution and startup artifact materialization. The
sidecar pool is an allocator reduction only; it does not claim Node parity.
Formatter remains independent and was not run.

The follow-up warmed, endpoint-isolated run measured native `/api/posts` at
`1011 req/s` with p95 `1.118 ms`, versus the equivalent Node control at
`4355 req/s` with p95 `0.344 ms`, both with 30 successful requests at
concurrency `1`. Native readiness was about `104 ms` and Node readiness about
`105 ms`; startup is therefore not the explanation for this steady-state gap.
The remaining deficit is inside the VJ managed request/response call graph.

### Compiler-owned static JSON object ABI checkpoint — 2026-08-30

Object literals in native code now use compiler-owned `_json_static_object_new`
and `_json_static_object_set` contracts. Primitive fields are written directly
into the owning JSON object; clone, decode, dynamic object mutation, and the
generic `_json_object_set_value` path retain their existing ownership semantics.
The VM/native pipeline passed `130 total, 260 passed, 0 failed`, including the
cross-module clone and composed-object contracts. A real isolated VJBlog
`/api/posts` run with 30 requests at concurrency `1` measured `1095 req/s`
and p95 `1.063 ms`; the equivalent Node control measured `3594 req/s` and
p95 `0.473 ms`, with all requests returning 200 and graceful shutdown.

This closes one representation-level waste but yields only a modest product
change, so it receives no Node-parity credit. The remaining gap is the managed
Request/Response call graph, boxed values, and request-scope lifecycle. A
100-request attempt was rejected by the application's 429 limit and is not
used as evidence. Formatter remains independent and was not run.

### Request nursery bulk-reset checkpoint — 2026-08-30

The native request scope now records whether the active request performed a
promotion or asynchronous escape. Requests without escapes use a bulk-reset
teardown path: they skip per-object returned-root scans and global root-lock
lookups, then recycle the request-local arrays/objects/boxed values. Escaping
requests retain the precise promotion and root-check path.

On the real isolated VJBlog ReleaseFast listener, `/api/posts` improved from
`386 req/s` / p95 `2.710 ms` to `1011 req/s` / p95 `1.103 ms`; the mixed
`/health`, `/api/posts`, `/api/metadata` workload improved from `239 req/s` /
p95 `6.135 ms` to `582 req/s` / p95 `3.203 ms`. `/api/metadata` improved from
`119 req/s` / p95 `8.999 ms` to `306 req/s` / p95 `3.533 ms`. All measured
requests returned HTTP 200 and exited gracefully.

The runtime wrapper suite and native pipeline suite passed after the change.
This is a verified request-lifecycle improvement, not Node parity: the same
Node control remains about `4003 req/s` on the mixed workload. The next owning
slice is the fixed Request/Response frame and direct managed call graph, which
must remove the remaining per-field ABI/boxed-value work while preserving
promotion at stored, returned, and async boundaries. Formatter remains
independent and was not run.

### Monomorphic dynamic leaf inlining checkpoint — 2026-08-30

The mid-tier graph builder now consumes a monomorphic function/closure call
target together with the callee's one-argument integer leaf shape. For a
bounded same-module integer negation or add/subtract/multiply-by-constant
leaf, it emits the existing target guard and integer graph nodes while
removing the child activation. Guard failure resumes at the original call
bytecode offset; polymorphic, cross-module, native, unsupported, and
non-integer cases retain the ordinary known-target path. The focused dynamic
call graph regression and complete VM suite passed (`1/1` and `167/167`) on
macOS Debug. This is the first generic feedback-driven dynamic-call inlining
slice; no VJBlog throughput or Node-parity credit is assigned until an
alternating real listener A/B exists. Formatter remains independent and was
not run.

### Baseline-tier diagnostic after entry metadata cache — 2026-08-30

The five-pair `tests/fixtures/baselineTierBenchmarkWorkload.vj` run measured
`6465.271 ms` median for the interpreter and `100.456 ms` for the baseline
tier, or `64.359x` by the harness median (`formatter: independent-not-run`).
This is evidence that the existing bytecode-to-machine-code baseline tier is
effective on the synthetic fixture; it cannot isolate the newer metadata-cache
change because there is not yet an equivalent runtime switch for disabling only
that cache. No performance credit is assigned. A trace-free real VJBlog A/B and
a managed Request/Response region remain required.

The follow-up cache-only A/B added `VJ_VM_BASELINE_PLAN_CACHE=0`: cache enabled
measured `100.458 ms` median and cache disabled measured `99.775 ms` median over
five interleaved pairs. The approximately `0.68%` difference is within this
fixture's noise and slightly favors the disabled run; the cache therefore gets
no performance credit and is not the source of the Node/VJ gap.

### Async promotion generation guard checkpoint — 2026-08-30

Each asynchronous mid-tier promotion now records the VM execution generation
at scheduling time. `vj_vm_reset` advances that generation, and owner-side
publication rejects stale worker results; shutdown joins and releases all
pending jobs. The VM suite remains `161/161` after this lifecycle change. This
closes stale-result protection for reset, while module replacement and
multi-generation cancellation tests remain open. Formatter remains independent
and was not run.

### Bounded asynchronous mid-tier queue checkpoint — 2026-08-30

The asynchronous mid-tier handoff now accepts up to four in-flight promotion
jobs instead of dropping every candidate while one compile is active. Each job
owns an immutable feedback snapshot and worker result; the owner thread
consumes completed jobs and remains the only publisher/destructor of executable
code. VM tests passed `161/161`; the single-listener ReleaseFast validation
remains `30/30` HTTP 200 from the preceding handoff checkpoint. This closes
bounded scheduling, not generation cancellation or compiler parallelism
throughput; those remain open. Formatter remains independent and was not run.

### Loop-header phi and local-liveness checkpoint — 2026-08-28

Backward edges now identify loop headers instead of being accepted as ordinary
predecessors or rejected wholesale. A loop header waits only for its entry or
forward predecessors, creates provisional phis for live-in values, builds the
body against those identities, and then appends backedge inputs in predecessor
order. Representation or locals/operand-stack shape mismatches fail closed
when the cyclic state is completed.

Local liveness is a backward fixed-point dataflow over each block's use/def
sets and CFG successors. `liveIn` and `liveOut` local-slot lists are published
on the graph. The focused loop updates `local0` through a tagged add and proves
that the header phi has the entry parameter followed by the backedge update.
A second unused parameter is absent from `liveIn` and receives no phi. A
negative fixture leaves an extra operand on the backedge and is rejected as
invalid bytecode rather than producing a mismatched cyclic frame.

This is graph construction, not executable optimization. Critical-edge
splitting, nested/irreducible-loop policy, machine lowering, tier installation,
and deoptimization execution remain open. VM acceptance passes `122/122` in
macOS Debug, macOS ReleaseFast, and Linux x86_64. Formatter remains independent
and was not run.

### Critical-edge splitting checkpoint — 2026-08-28

CFG construction now splits every edge whose source has multiple successors
and whose destination has multiple predecessors. Each split inserts one
synthetic block with a single predecessor, a single successor, and an owned
`Jump` node. That block is the unique legal future placement for edge-specific
phi moves; neither the source nor destination block needs to execute moves for
an unrelated path.

Backedges are now explicit CFG metadata rather than inferred from block-ID
ordering. This is required because synthetic blocks are appended after decoded
bytecode blocks and therefore cannot be classified safely by numeric position.
Loop-header readiness, provisional-phi construction, and backedge finalization
all consume the explicit relation. The focused fixture proves the critical
edge is replaced and that no critical edge remains in the resulting graph.

Nested/irreducible-loop policy, machine lowering, tier installation, and
deoptimization execution remain open. VM acceptance passes `123/123` in macOS
Debug, macOS ReleaseFast, and Linux x86_64. Formatter remains independent and
was not run.

### Natural-loop dominance and irreducible-CFG checkpoint — 2026-08-28

The loop prepass now follows the V8 Maglev model instead of inferring loops
from bytecode/block order. Maglev performs a bytecode prepass for branch
targets, loops, assignments, and liveness before its forward SSA build, and its
loop processing requires reducible entry. VJ now computes block dominators,
classifies DFS retreating edges, and accepts a retreating edge as a natural
backedge only when its destination dominates its source. The implementation
references the [Maglev architecture description](https://v8.dev/blog/maglev)
and current [Maglev loop processing](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/src/maglev/maglev-loop-peeler.cc).

Natural-loop bodies are recovered backwards through predecessors and publish a
per-block `loopDepth`. A focused reducible nested-loop fixture proves outer
depth one and inner depth two while preserving provisional-loop-phi behavior.
A two-entry cyclic region whose retreating edge target does not dominate its
source fails closed with `UNSUPPORTED_BYTECODE`. A separate acyclic fixture
uses a backward bytecode-layout edge and remains accepted, proving that layout
direction is not being mistaken for cyclic control flow.

This closes the current nested/reducible and irreducible fail-closed policy; it
does not implement node splitting for irreducible control flow. Complete frame
states, machine lowering, tier installation, representation selection, and
deoptimization execution remain open. VM acceptance passes `126/126` in macOS
Debug, macOS ReleaseFast, and Linux x86_64. Formatter remains independent and
was not run.

### Eager/lazy interpreter-frame checkpoint — 2026-08-28

The current non-inlined mid-tier surface now follows Maglev's split between
eager and lazy deoptimization metadata. V8 attaches eager information to checks
that can fail before an operation commits and lazy information to calls or
side-effecting nodes whose result must be placed after return; each deopt frame
captures the interpreter-visible values needed for reconstruction. The VJ
contract is based on the official [Maglev compiler
documentation](https://chromium.googlesource.com/v8/v8.git/+/refs/heads/main/docs/compiler/maglev/compiler-maglev.md)
and [Maglev frame-state implementation](https://chromium.googlesource.com/v8/v8/+/main/src/maglev/maglev-graph-builder.cc).

`CheckInt64` and overflow-capable `Int64Add` now carry eager frames that resume
at the current bytecode without a result slot. Generic `TaggedAdd` carries a
lazy pre-operation frame, the following resume bytecode offset, and one result
placement at the original lhs operand-stack slot. Graph validation rejects any
deopting node without a frame, invalid SSA references, malformed eager result
metadata, or a lazy result range outside the captured stack.

Frame values now distinguish SSA-node inputs from interpreter materializations.
The VM initializes parameter-excess locals to null, so snapshots record those
locals as explicit materialized nulls rather than ambiguous `UINT32_MAX`
values. Loading such a local emits a tagged `NullConstant`; a focused fixture
proves the valid interpreter behavior is no longer rejected by mid-tier graph
construction.

This completes exact frame metadata for the currently supported, non-inlined
mid-tier bytecode surface. Parent/inlined frames, continuation frames, machine
location translation, generated deopt exits, and runtime reconstruction remain
open. VM acceptance passes `127/127` in macOS Debug, macOS ReleaseFast, and
Linux x86_64. Formatter remains independent and was not run.

### Primary-object hidden-class feedback checkpoint — 2026-08-28

V8 gives objects with the same layout a shared Map/HiddenClass and lets inline
caches and optimizing compilers guard that identity before issuing a fixed
field access. VJ now applies that model to the primary VM object representation,
not only to the previously isolated `ShapedObject` utility. The implementation
follows the official V8 descriptions of [fast properties and HiddenClasses](https://v8.dev/blog/fast-properties),
[Maps and transition arrays](https://v8.dev/docs/hidden-classes), and Maglev's
[`CheckMaps` plus field-load graph model](https://chromium.googlesource.com/v8/v8.git/+/refs/heads/main/docs/compiler/maglev/compiler-maglev.md).

Each VM owns one hidden-class registry. A typed-object descriptor builds one
immutable transition chain and caches the final `Shape*`; every instance of
that descriptor shares the identity. Primary `VjObject` values keep the shape
as a non-owning VM-lifetime pointer. Expanding the field layout or changing a
named layout invalidates the pointer and moves the value to the slow/dynamic
mode, so compiled guards cannot keep accepting a stale layout.

Interpreter warmup now records receiver shape, nominal type, field count, and
result/value representation at exact `O_GET/O_SET` bytecode offsets. Stores
capture both pre-store and post-store shapes. Feedback transitions through
uninitialized, monomorphic, polymorphic, and megamorphic states with four
tracked shapes. Mid-tier consumes only a monomorphic access whose field index
is in bounds and, for stores, whose pre/post shape is unchanged. It emits an
eager `CheckObjectShape` with the exact pre-operation frame followed by a
fixed-index `LoadField` or `StoreField`. Polymorphic input is rejected rather
than incorrectly compiled as monomorphic.

The focused test proves shared identities, real warmup collection, guarded
load/store graph construction, polymorphic rejection, and shape invalidation
after expansion. VM acceptance passes `128/128` in macOS Debug, macOS
ReleaseFast, and Linux x86_64. This is still graph infrastructure: machine-code
lowering, executable IC stubs, polymorphic dispatch, dynamic-object transition
re-entry, write barriers in generated code, installation, and listener A/B
evidence remain open. No throughput credit is assigned. Formatter remains
independent and was not run.

### Shared dynamic-call feedback checkpoint — 2026-08-28

V8 allocates feedback vectors lazily for functions that become warm and uses
call-site feedback to distinguish stable targets from polymorphic or
insufficient-feedback sites. Maglev consumes processed call feedback, checks a
stable target before reduction/inlining, and deoptimizes when the speculative
contract no longer holds. This slice follows the official V8 descriptions of
[lazy feedback allocation](https://v8.dev/blog/v8-release-79),
[feedback-vector cost and optimization ownership](https://v8.dev/blog/v8-lite),
and Maglev's current
[`BuildCallWithFeedback`](https://chromium.googlesource.com/v8/v8/+/60306c0a3f993a11e24cd71123b3718780ac2aed/src/maglev/maglev-graph-builder.cc).

VJ dynamic `BC_CALL` sites now record exact closure, function, or native target
identity at the owning bytecode offset, together with argument count and the
underlying bytecode function/module metadata. The shared vector transitions
through uninitialized, monomorphic, polymorphic, and megamorphic states with
four retained targets ordered by observation count. Interpreter warmup creates
the observations before baseline compilation. Baseline dynamic calls continue
recording into the same vector, so a target change after tier-up becomes
visible to every later optimizing tier instead of remaining baseline-private.
Because the entries retain exact heap identities, the VM root walk now visits
all recorded call targets; closure environments, functions, and native targets
cannot be collected while a feedback vector still references them.

The focused regression executes 31 real interpreter calls against one closure,
observes 24 post-threshold monomorphic samples, then changes the callee argument
on the baseline-threshold call and proves that the same vector records the
second closure and becomes polymorphic. VM acceptance passes `129/129` in
macOS Debug and ReleaseFast. The test also removes the first closure from all
ordinary roots, forces GC, and proves the feedback-owned target remains valid.
The Linux x86_64 cold amd64-container compile was
terminated after its active Zig process stopped accumulating CPU time; Linux
therefore remains explicitly unaccepted for this checkpoint.

Mid-tier now decodes dynamic `BC_CALL`. A monomorphic site emits an eager
`CheckCallTarget` carrying exact closure/function/module identity followed by a
lazy `CallKnownTarget` with the pre-call interpreter frame, next bytecode,
argument count, and result slot. Cold or polymorphic feedback emits
`CallGeneric` with the same lazy-result contract and no stale target guard.

This is feedback and graph ownership, not a performance result. Stable-call
inlining, machine lowering, runtime deoptimization reconstruction,
installation, and randomized real-listener A/B evidence remain open. No
throughput credit is assigned. Formatter remains independent and was not run.

### Feedback-guided executable dynamic-inline checkpoint — 2026-08-28

The shared call-target vector now changes an installed executable path rather
than ending at graph metadata. When interpreter warmup proves that a dynamic
`BC_CALL` is monomorphic, the target is an exact function or closure value in
the same module, the target has no captures, and the callee is the supported
integer leaf shape, baseline compilation emits an exact tagged-callable-bits
guard followed by the callee arithmetic directly in the caller's machine code.
No generic call helper or child activation exists on the successful path.

The target, integer-tag, and overflow guards all precede stack mutation. A
failed guard therefore returns the original bytecode PC and untouched
callee/argument slots to the interpreter, which executes the `BC_CALL` once.
The focused test warms the first closure, proves the installed site is
monomorphic and inlined with zero child executions, switches to a second
closure and observes exactly one deoptimization, then calls the first closure
again without a second deoptimization. Existing tier-to-tier and polymorphic
dispatch tests explicitly disable inlining so they continue proving those
independent contracts. VM acceptance passes `130/130` in macOS Debug and
ReleaseFast.

The first source-level benchmark invalidated the closure-only implementation:
the real language fixture produced a function target, so enabled and disabled
builds both emitted 316-byte generic `applyIncrement` code and showed no stable
gain. After fixing the owning target-kind gap, a 15-pair ReleaseFast run of two
million dynamic calls measured `216.233 ms` generic dispatch versus
`105.378 ms` feedback inlining; the paired-speedup median is `1.778x`. An
independent traced run shows generic `applyIncrement` at 316 bytes plus a
separately compiled and executed 380-byte `increment`, while the enabled path
emits a 464-byte `applyIncrement` and never compiles or executes the child.
This is local dynamic-call evidence, not listener evidence.

This is the first feedback-produced to feedback-consumed to executable-guarded
slice for dynamic calls. It is deliberately not a product-performance claim:
captured closures, cross-module targets, broader callee bodies, polymorphic
inline caches, parent/inlined deoptimization frames, true mid-tier machine-code
installation, Linux x86_64 acceptance, and randomized real-listener A/B remain
open. Formatter remains independent and was not run.

### Managed direct-call boundary — 2026-08-29

The native tier now admits a direct `IR_CALL` only when its target resolves to
a same-module, synchronous, non-variadic, non-capturing leaf with scalar/`any`
ABI types and no nested call or closure operation. A focused VM→LLVM→JIT test
executes a local `any` helper and preserves exact tagged bits
(`zig build test-cpp20-runtime`: `7568/7568`). Runtime, interface, dynamic,
recursive, and nested calls remain rejected. This closes one machine-code island
but is not general call inlining, managed ownership proof, or Express throughput
credit.

The promoted managed-entry ABI now wraps calls in resolver-provided argument
scopes using the original `VjValue.bits`; a focused field-write regression
proves balanced begin/end hooks (`test-cpp20-runtime`: `7977/7977`). This is a
GC ownership boundary proof with observable hooks, not yet allocation-triggered
production listener evidence.

### Current ReleaseFast source boundary — 2026-08-29

The latest three-round c16/3000 shape workload measured Node/Express at
`31,019.2 req/s`, VJ source at `14,446.8 req/s`, VJ native at `52,189.0
req/s`, and VJ raw-frame native at `53,339.3 req/s`. This confirms that the
remaining competitiveness gap belongs to source execution, not HTTP transport
or native response commit. The source lane still falls through interpreter and
generic managed-call boundaries; the experimental mid-tier is not promoted
because a forced Debug c16 run produced `socket hang up`. The source-tier,
managed-value, frame-reentry, and deoptimization gates remain open. Formatter
is independent and was not run.

The installed baseline child-plan path now skips repeated promotion-controller
and invocation-feedback checks after a call-site identity/code validation.
This is a tier-crossing reduction only; cross-function frame reuse, managed
representation lowering, and real-listener performance proof remain open. A
three-round c16/3000 diagnostic A/B observed `16,162 req/s` with the child-plan
fast path versus `15,389 req/s` without it, but the Node control also varied
between groups; the result is retained as positive diagnostic evidence, not a
stable product-performance claim.

### Cross-module LTO validation — 2026-08-30

The explicit `VJ_NATIVE_STDLIB_LTO=1` path was rebuilt on macOS ARM64 and
exercised with one c16/100 shape round. The LTO native executable measured
`23,543.95 req/s` with `401.57 ms` readiness; the adjacent ordinary-object
run measured `24,928.85 req/s` with `936.61 ms` readiness. This workload is
mostly handled by the native route plan before the generic `sendJson` chain,
so it does not prove cross-module inlining or a throughput gain. The startup
pair is also insufficient to separate process/page-cache variance from
artifact cost. Repeated c1/c16/c64, cold-filesystem, emitted-call, and a
generic managed-chain workload remain open; the LTO path stays explicit and
opt-in.

The follow-up c16/100 run with `BENCHMARK_NATIVE_ROUTE_PLAN=0` isolated the
generic managed chain: LTO native measured `11,736.92 req/s` and ordinary
object native `11,891.73 req/s`. The absence of an LTO throughput delta shows
that this path remains closure/VM dispatch rather than an LLVM-visible managed
region. The next implementation owner is the ordinary handler managed-native
entry contract; route-plan and LTO measurements must remain separate lanes.

### AOT symbol and handler-ABI audit — 2026-08-30

Inspection of the emitted macOS ARM64 executable confirmed that the AOT image
does contain machine-code symbols for application functions such as `_health`,
`_echo`, and `_buildApp`, alongside generated dispatch metadata. This does not
mean that an ordinary Express handler can use those addresses directly.
Targeted disassembly shows the lowered HTTP handlers receive native
request-frame and response-sink pointers and call the frame/runtime ABI. The
ordinary request path still represents its handler as a managed VJ closure and
enters the checked closure/VM dispatch contract.

Consequently, an address-only `closure -> AOT symbol` binding would be an ABI
violation: it would pass tagged managed values to a frame-handler entry, with
no shared GC-root, allocation, exception, or deoptimization protocol. The
correct next slice is a compiler-emitted managed-handler entry contract that
explicitly declares value representation and ownership mode, while retaining
the existing frame sidecar ABI as a separate proven specialization. The AOT
symbol audit closes the “missing code generation” hypothesis but does not close
generic handler native execution.

### Integrated listener dispatch-boundary audit — 2026-08-30

The audit initially suspected that the integrated listener bypassed the VM
native-tier because it contains a raw native dispatch call. Source tracing
confirmed that this callback belongs to the VM-less AOT/native executable path;
the VM source network backend already dispatches requests through
`vj_vm_call_value`. An attempted cross-link VM bridge was rejected because it
would make the native-link archive depend on VM-only symbols and would not
change the current AOT hot path. The AOT path therefore retains its explicit
validated frame/direct ABI. The real remaining owner is continuous AOT managed
handler lowering and removal of generic runtime-call boundaries, not a VM
bridge. No performance credit is assigned by this audit.

The fresh ReleaseFast c16/100 one-round control after this audit measured Node
Express at `10,166.6 req/s`, VJ source Express at `13,778.6 req/s`, and VJ native
Express at `24,788.3 req/s`; the raw-frame controls measured Node at
`18,069.7 req/s` and VJ at `25,896.7 req/s`. This is a valid short stability
sample, not a multi-round product win: the native result uses the explicit
frame/direct ABI and the source result uses the VM source loop. The remaining
comparison is the same-semantics managed-handler workload with randomized
cold/warm rounds.

### Native-tier cold-start correction — 2026-08-30

The native-tier switch was found to disable the installed semantic pack and to
force eager per-module IR retention. That made the VM rebuild 28 benchmark
modules before opening the listener, which is the opposite of V8's lazy
baseline-to-optimized pipeline. The startup path now keeps module IR out of
the cold process and exposes it only through the promotion provider; cached
execution also keeps the normal cache path. The fix is a root startup-path
correction, not a tier-disablement.

The pre-fix probe measured source startup at approximately `3,079.6 ms` with
`VJ_VM_NATIVE_TIER=1` and a fresh cache. After the fix, an isolated fresh-cache
run loaded the semantic pack in `56.5 ms`, rebuilt only the application entry,
and reached the listener in roughly `181.9 ms`; it measured `11,593.2 req/s` at
c16/100. The same run measured Node Express at `8,339.5 req/s` and VJ native
frame execution at `23,789.2 req/s`. The dedicated real VM promotion gate also
passed at 1,000 calls, including managed-ABI rejection telemetry. This closes
the accidental eager-startup regression only; generic managed-handler native
execution and multi-round parity remain open. Formatter was not run.

The follow-up one-round c16/1,200 real HTTP run makes the remaining gap
explicit: Node Express reached the port in `90.2 ms` and application readiness
in `94.9 ms`, VJ source reached the port in `1,015.8 ms` and readiness in
`1,016.7 ms`, and the already-built VJ native executable reached the port in
`407.2 ms` and readiness in `407.5 ms`. Once serving, throughput was Node
`24,777.6 req/s`, VJ source `24,791.4 req/s`, and VJ native `54,975.4 req/s`;
all 1,200 requests and response body assertions passed. This isolates the
current shortfall to process startup, especially source compilation/module
initialization and native executable loader/runtime initialization, rather than
the HTTP dispatch loop. It does not claim a cold-filesystem or multi-round win.
Formatter was not run.

The three-round c16/200 control also separates cold artifact loading from the
steady path: VJ native external readiness was `841.1 ms`, `12.9 ms`, and
`11.9 ms`, while its internal listener trace remained about `1.1 ms` on
average. VJ source readiness was `57.4 ms`, `50.0 ms`, and `52.6 ms` after the
cache was warm. This confirms that a single spawn-to-health number combines
executable/dynamic-loader/page-cache effects with runtime startup; the next
startup gate must report those boundaries independently. This remains
diagnostic evidence, not a cold-filesystem parity result. Formatter was not
run.

The source lane now records the same internal startup trace as the native lane.
In a follow-up ReleaseFast c16/100 run with the installed pack available, the
source trace measured parse `0.36 ms`, semantic-pack load `55.17 ms`, pack
materialization `30.73 ms`, VM creation `1.13 ms`, dependency initialization
`10.45 ms`, and `vm.top-level.run` `19.79 ms`; the listener call itself was
`0.62 ms`. The external spawn-to-readiness value was `178.4 ms`. This corrects
the earlier cold-run attribution: the previously observed ~850 ms interval is
not a stable application-bootstrap cost when the pack/cache admission path is
valid. Future comparisons must retain both internal phase traces and external
spawn measurements. Formatter was not run.

The benchmark reader was corrected to recognize both `listener.ready` (VM
source) and `native.listener.ready` (AOT/native) events. A ReleaseFast c4/50
verification now reports source internal listener time (`33.86 ms`) and native
internal listener time (`1.42 ms`) instead of silently returning `null` for the
source lane. This is a measurement-contract correction; the small run is not
performance evidence.

### Mid-tier re-entry stability checkpoint — 2026-08-29

Forced mid-tier execution exposed a real Arm64 relocation failure in the nested
invocation contract: the generated frame cached the VM slot base in `x20`, but
several reentrant child/allocation helpers could grow the VM value stack without
reloading that base. Under the HTTP workload this left later spills pointing at
the old allocation and could terminate the listener with `SIGBUS`. The owning
fix reloads `x20` after every reentrant allocation/call path and leaves nested
mid-tier execution enabled; no tier-disablement or baseline-only workaround is
used.

After rebuilding the exact ReleaseFast artifact and setting
`VJ_ARTIFACT_ROOT` explicitly, the real Node/VJ HTTP benchmark passed 300/300
requests at concurrency 16 with nested mid-tier enabled. The one-round sample
measured Node Express at `15,357.97 req/s`, VJ source at `16,114.23 req/s`, and
VJ native at `15,703.89 req/s`; this is stability/diagnostic evidence only and
does not establish a product performance win. The source path still contains
generic managed-value and VM boundary work, while raw-frame/native paths remain
a different workload. Multi-round randomized listener evidence remains open.
Formatter is independent and was not run.

### Real VJBlog source/native baseline checkpoint — 2026-08-30

The product API baseline confirms the two separate bottlenecks. In the source
lane, cold isolated startup reached readiness in `3789 ms`; the run reported
`6382.46 ms` of module-pack/IR preparation, while the 10-request workload had
`1.16 ms` p95 latency. The built native lane reached readiness in `1132 ms`
with about `20 MB` RSS, but its real database/business workload measured
`14.54 ms` p95 and about `174 req/s`; a second native round reached readiness in
`106 ms` with `14.35 ms` p95. These measurements do not transfer the minimal
fixture's throughput to VJBlog and leave real Node API comparison, prepared
artifact startup, and business-path optimization open. Formatter is
independent and was not run.

### Owner-thread event-loop experiment checkpoint — 2026-08-30

Node's owner-thread event-loop model was tested against the current libhv
blocking API. The experiment was rejected and its code was removed: enabling
the path produced about `953 ms` first-round Express readiness and `10.46 s`
for raw-frame, with shutdown/loop ownership coupled inside callback
registration. This is evidence that `http_server_run(wait=1)` is not a direct
replacement for the current backend ABI. The required next step is a
non-blocking owner-loop API with explicit start, run/pump, and stop lifecycle
boundaries; no owner-thread performance credit is assigned. Formatter is
independent and was not run.

### Node/V8 cold-start mechanism alignment checkpoint — 2026-08-30

The current evidence confirms that VJ's remaining gap is architectural rather
than a missing handler micro-optimization. Node's supported snapshot model
initializes application state at build time, deserializes it at process start,
and invokes an explicit deserialize-main function; its snapshot path also has
an explicit code-cache tradeoff and serialization boundary. VJ now has the
corresponding versioned image header, relocatable primitive-state codec, and
deserialize-main ordering, but not yet a complete relocatable module/heap/GC
snapshot or real VJBlog A/B evidence. The next owner task remains extending
the state boundary without serializing process-local resources, then measuring
cold process-to-first-response against the same Node control. Formatter is
independent and was not run.

### Native listener readiness correction checkpoint — 2026-08-30

The native integrated path now installs the callback and route plan before
calling `http_server_run(wait=0)`, then treats the successful synchronous
socket bind as listener readiness. It no longer blocks the owner thread on
libhv's second-thread `onWorkerStart` queue event. That wait was a VJ-added
lifecycle barrier, not a Node-equivalent requirement, and produced the
multi-second first-process stalls seen in the benchmark.

The real middleware gate passed after the change. In the same macOS arm64
two-round harness, native Express readiness was `376 ms` then `26 ms`, and
raw-frame readiness was `374 ms` then `29 ms`; steady-state throughput was
`19,787 req/s` and `19,300 req/s` respectively. This closes the listener
ordering/readiness defect, but does not close executable/runtime cold startup.
Formatter is independent and was not run.

### Native integrated deferred-listen lifecycle checkpoint — 2026-08-30

The libhv backend now defers opening the native integrated HTTP socket until
the native callback and immutable route plan have been installed. Legacy VM
listeners retain the existing immediate-start path. This makes the startup
ordering match the Node model (`app wiring` before `listen`) and removes the
accept-before-dispatcher race; it is a correctness/ownership fix, not a cold
startup performance claim. The real `make check-native-http-middleware-plan`
gate passed on macOS arm64 after the change. Formatter is independent and was
not run.

### Cold-process versus steady-state evidence checkpoint — 2026-08-30

The controlled three-round HTTP benchmark now separates the real VJ native
cost from steady-state request execution. Across 50 requests at concurrency
16, VJ Express native averaged `21,750 req/s` with mean p95 `1.32 ms`, while
Node Express averaged `6,117 req/s` with mean p95 `7.14 ms`. The raw-frame
comparison measured VJ native `23,668 req/s` and Node `12,155 req/s`, with VJ
mean p95 `1.22 ms` versus Node `3.68 ms`.

The startup column shows the unresolved gap: VJ Express native was
`947.8 ms` on the first cold process and `27.7/28.0 ms` on the following two;
raw-frame native was `432.2 ms` then `28.7/26.0 ms`, while Node was
`115.2 ms` then `58.7/58.3 ms`. Internal native traces reach the listener in
about `1.6 ms`, so the dominant unresolved cost is outside the HTTP handler:
process image/dyld and first-process runtime initialization, plus a remaining
first-request/startup scheduling boundary. This evidence does not justify a
general Node startup claim; it selects executable-image and persistent-runtime
work as the next owner. Formatter is independent and was not run.

### libhv event-loop readiness boundary checkpoint — 2026-08-30

The native libhv backend briefly experimented with using `onWorkerStart` as a
blocking readiness boundary. That was rejected after measurement: the callback
is delivered through a second-thread event-loop queue and was not reliable as a
VJ lifecycle signal. The final contract is that callback and route plan
installation happen before `http_server_run(wait=0)`, while the successful
synchronous socket bind is the listener-ready boundary. The real native
listener gate passed, and the VM suite remained `167/167`. Formatter is
independent and was not run.

### Native managed-route activation and ABI correction — 2026-08-30

The previous route-plan zero-hit result was traced to three implementation
defects rather than a missing benchmark flag: the plan rejected enabled
logger/CORS state, error middleware records use kind `3` (not kind `2`), and
the typed Request frame could be backed by stack storage while a managed
middleware still owned it. The runtime now lowers the error-chain record
correctly, keeps managed-request contexts heap-owned, merges cached App
headers at the transport boundary, emits the access-log record at response
commit, and passes a VJ-compatible zero-argument `next()` trampoline.

Evidence: `zig build` passed; the real `vjblog/tests/integration/test_jwt_api_http.sh`
passed with the AOT API and migration artifacts, covering login, Bearer
session, admin reads/mutations, refresh rotation and replay rejection,
logout, missing-Bearer rejection, and CORS preflight. A real native listener
probe returned HTTP 200 for `/health` and `/api/posts`, with
`route_plan_hits=3/3`; the route plan reported `enabled=1` and eleven exact
routes. The two-request diagnostic recorded `118.2 req/s`, `9.22 ms` median,
and `1135.1 ms` cold readiness; it is a correctness/activation checkpoint,
not a statistically sufficient Node comparison. Formatter is independent and
was not run.

### Managed dispatch and benchmark transport revalidation — 2026-08-30

The native VJBlog path now keeps separate thread-local monomorphic dispatch
entries for two- and three-argument calls, preventing middleware and route
handler call sites from evicting each other. A same-target 80-request,
concurrency-8 real-listener run remained at `104.5–105.6 req/s`, client p50
`76.2–76.3 ms`, and native profile dispatch `5.732–5.761 ms`; this confirms
the cache change is safe but not a material bottleneck reduction. The VJBlog
benchmark client was also corrected to use a keep-alive `http.Agent`, matching
the Node HTTP harness; the result did not materially change. The remaining
cost is therefore inside managed VJ execution, with the profile still showing
668 boxed values, 570 stored roots, and substantial scope cleanup per request.
Typed Request/Response materialization and request-scope lifecycle are the
next owners. This is not a Node parity claim. Formatter remains an independent
lane and was not run.

### Request hot-path metadata registration removal — 2026-08-30

Stage timing identified `native_register_linked_introspection_metadata_impl()`
inside every typed Request construction as the dominant cost: it consumed
`4.8–10.4 ms` per request while object allocation itself was below `0.03 ms`.
The runtime now registers linked metadata once with `std::call_once` during
route-plan construction; the request path only uses the already-resolved type
id. In the same real VJBlog native listener workload (80 requests,
concurrency 8), typed Request construction fell to `0.018–0.112 ms`, native
dispatch fell to `2.427 ms` average, throughput reached `157.0 req/s`, and all
80 responses were HTTP 200. This is a measured VJ improvement, not yet a Node
parity claim; the remaining managed middleware/handler and scope allocation
costs remain open. Formatter is independent and was not run.

### Fixed-arity hot-entry ownership correction — 2026-08-30

The two fixed-arity dispatch functions had separate thread-local cache slots,
but their implementations were accidentally reading each other's slot. That
cross-arity ownership bug caused the stable middleware and route-handler call
sites to evict one another, defeating the intended monomorphic fast path. The
runtime now binds `_call_fn2` to the two-argument entry and `_call_fn3` to the
three-argument entry. A repeated real VJBlog listener run (80 requests,
concurrency 8) returned `80/80` HTTP 200 responses and reached `161.6 req/s`,
up from the preceding `157.0 req/s` baseline. This closes a dispatch-cache
correctness/performance defect; it is not a Node parity claim. Formatter is
independent and was not run.

### Request-scope ownership lookup correction — 2026-08-30

`native_request_scope_owns_aggregate()` was linearly scanning the request
allocation vectors on every argument retain/release even though the runtime
already maintained thread-local ownership sets for the same handles. The
lookup now uses those sets directly, preserving the existing promotion and
destruction rules while making the ownership test O(1). A repeated real
listener run remained statistically unchanged at `161.5 req/s` with `80/80`
HTTP 200 responses, so this is a confirmed complexity correction but not a
material throughput gain in this workload. Formatter is independent and was
not run.

### Request-return tracking early exit — 2026-08-30

Request-local synchronous aggregates were being fully decoded and checked by
`native_track_returned_aggregate()` before the lower-level tracker discarded
them as nursery-local values. The request-scope/async-root decision now occurs
at the entry point, so only values with an explicit async escape continue into
aggregate classification. The real listener remained effectively unchanged
at `161.7 req/s` with `80/80` HTTP 200 responses, establishing that this
bookkeeping path is not the dominant remaining cost. Formatter is independent
and was not run.

### Stable pointer-call inline fast path — 2026-08-30

For stable fixed-arity pointer-only signatures, the runtime now invokes the
validated target directly after a monomorphic cache hit instead of entering
the generic argument-category and return-category dispatcher. Cache misses and
non-matching signatures retain the checked path. After rebuilding the AOT API,
the same real listener workload (80 requests, concurrency 8) reached
`168.1 req/s` with `80/80` HTTP 200 responses, versus `161.7 req/s` before.
This is a measured fast-path gain, not Node parity. Formatter is independent
and was not run.

### Startup tier boundary correction — 2026-08-30

### Module publication complexity correction — 2026-08-30

Startup tracing isolated the cold VM gap to module publication: the old path
rescanned all bytecode for every private function candidate. A single linear
scan now indexes referenced global-name constants, making publication checks
constant-time by name index. The rebuilt real linked VJBlog listener measured
publication at about `18 ms` and total module load at `33 ms`, versus about
`1.545 s` and `1.56 s` before; `/health` returned 200. `zig build test-vm`
remains `161/161`. This closes one load-complexity defect, not startup-image or
Node parity. Formatter is independent and was not run.

Cold linked VM evidence remains dominated by module initialization and
top-level execution, not artifact loading: the same VJBlog artifact measured
about `35 ms` artifact load, `1-5 ms` VM creation, `1.6-1.7 s` module
initialization, and `1.1-1.5 s` top-level execution. Eagerly routing general
`vj_vm_call_value()` through baseline violated the lazy feedback contract;
normalizing direct-call stack shape also reproduced a real listener stack
pointer overflow in the re-entrant network callback path. Those experiments
were reverted and `test-vm` is back to `161/161`. The remaining owner is a
versioned startup image/relocatable initialized module state, with an explicit
host-callback boundary; no VM startup speedup is credited. Formatter is
independent and was not run.

### Startup initializer direct-entry checkpoint — 2026-08-30

The application runner now enters indexed zero-argument module initializers
through the existing interpreter child-frame API when native tiering is off,
avoiding the generic callable adapter while preserving ordinary VM and host
callback semantics. The rebuilt real linked VJBlog listener passed `/health`
200 and `zig build test-vm` remained `161/161`. A paired local probe reduced
module initialization from about `1.676 s` to `1.589 s`, while readiness stayed
about `2.89 s`; no general startup or Node-parity credit is assigned. The
remaining primary owner is a versioned relocatable startup image.
Formatter is independent and was not run.

### Read-only bytecode backing-image checkpoint — 2026-08-30

`bc_read_file()` now retains the validated POSIX read-only mapping for the
serialized code, string table, and metadata sections instead of immediately
unmapping and copying those sections into a second heap image. Mutable module
indexes, function tables, debug records, and initializer names remain owned
allocations; `bc_module_destroy()` releases the mapping exactly once. The
ordinary heap-backed `bc_deserialize()` path is unchanged, and checksum,
version, metadata, and corruption validation still run before execution.

The aggregate-pack gate (including `VJ_VM_NATIVE_TIER=1`) and the real linked
VJBlog `vj-server` gate pass after this change. A server trace measured artifact
load at `19.5 ms`, VM creation at `0.45 ms`, and module initialization at
`15.3 ms`; listener readiness remains externally variable. This is an
allocation/page-sharing mechanism checkpoint, not a startup-time performance
claim. A versioned VM/application startup image with serialized relocatable
runtime state remains open, and formatter is independent and was not run.

### Fast launcher real acceptance — 2026-08-30

The full local launcher now passes its isolated acceptance gate after switching
the backend child to `bin/vj-server`. The first run took `6.588 s` to backend
readiness because the disposable database required the explicit migration
path; the next run reused the persistent compiler service and linked artifact
and reached backend readiness in `0.420 s` and React/Vite readiness in
`0.748 s`. The gate also verified unchanged artifact identity, stale compiler
identity replacement, and recovery after an owned compiler-service termination.
The checker now resolves the canonical Debug artifact through the shared
artifact resolver, so retained content-addressed build directories do not
make the acceptance gate ambiguous. These are local launcher measurements,
not a Node comparison; startup-image serialization and equivalent Node/VJBlog
measurements remain open. Formatter is independent and was not run.

### Startup measurement separation checkpoint — 2026-08-29

The startup audit now separates parent-observed spawn-to-first-response time
from the native process's own `native.listener.ready` trace. A directly
launched, already-built Arm64 native Express fixture reported approximately
`3.2 ms` from native process start to listener readiness; five parent-observed
spawn-to-first-response samples were `39.0 ms`, then `0.4–0.6 ms` while the
executable and dynamic loader state were warm. The earlier isolated `562 ms`
sample is therefore not sufficient evidence of a stable runtime-init cost and
must not drive VM/listener changes. Cold, warm, and packaged startup remain
separate acceptance dimensions. Formatter is independent and was not run.

### Compiled route metadata extraction checkpoint — 2026-08-29

The matched route index now flows through `RouteMatchResult`, allowing dispatch
to reuse registration-time segment metadata for ordinary static/parameter route
parameter extraction. Generic regex, optional, wildcard, and embedded patterns
retain the original route source and continue through the existing extractor.

Express stress, nested-router stress, route-info, and flattened nested-router
runtime fixtures pass. The implementation has not received broad performance
credit yet; complete valid-corpus and randomized listener evidence remain open.
Formatter is independent and was not run.

### Registration-time ordinary route automaton checkpoint — 2026-08-29

`RoutePatternInfo` now retains pre-split ordinary static/parameter segments
created during router construction. The request matcher consumes that cached
metadata for multi-segment routes and leaves regex, optional, wildcard, and
embedded-parameter forms on the existing general matcher. This follows the
same registration-time ownership principle as Express route layers, while
keeping the VJ API and precedence behavior intact.

The focused stress, nested-router stress, `testRouter`, and
`testMatchRouteInfo` fixtures pass. Several older fixtures fail during their
own semantic analysis because of unrelated `any` type errors; they do not
reach route execution. The two-round c16 diagnostic measured VJ source at
`2,835.8 req/s`; no broad throughput credit is assigned. Parameter extraction
and allocation-free automaton execution remain open. Formatter is independent
and was not run.

### Compiled route-segment fast-path checkpoint — 2026-08-29

The common route matcher now treats static segments as whole-string equality
and complete unconstrained `:parameter` segments as direct capture checks.
Complex parameter expressions retain the general recursive matcher, preserving
the existing semantics while removing character-by-character recursion from
the normal Express shape. The real listener trace reports no sampled
`matchSegmentPatternFrom` execution for this workload.

Express and nested-router stress suites pass. The two-round c16 diagnostic
measured VJ source at `2,843.0 req/s` versus Node/Express at `18,841.1 req/s`.
This confirms another source-tier reduction but does not close the gap; a
registration-time route automaton and continuous managed-region compilation
remain open. Formatter is independent and was not run.

### Request/router wrapper-boundary checkpoint — 2026-08-29

The request path no longer creates the zero-semantic `transportHeaderValue`
activation; its six hot call sites use the owning JSON accessor directly. The
router-core method/path/base-url/index accessors likewise preserve their bounds
behavior while avoiding a second `routeRecordAt` wrapper hop.

Express stress and nested-router stress pass. In the paired two-round c16
listener diagnostic, VJ source moved from `2,409.7` to `2,736.4 req/s`, or
`+13.6%`; the trace contains no `transportHeaderValue` samples. This is a
validated source-tier improvement, but not a general Node comparison result:
the remaining gap is still the compiler/runtime inability to form one
continuous managed region across the whole request path. Formatter is
independent and was not run.

### Cross-module array-leaf inline checkpoint — 2026-08-29

The `std.array.getAt` wrapper now shares `BC_A_GET` / `IR_ARRAY_GET` after an
explicit negative-index guard. Baseline decoding recognizes the actual lowered
wrapper body and can inline it across module ownership at a monomorphic call
site. The real tier trace reports `inlined: true` for the hot `getAt` sites and
zero child executions, so this checkpoint closes an executable mechanism slice,
not merely a source-level refactor.

Express stress and C++20 runtime acceptance pass, with the latter at
`7782/7782`. The two-round c16 listener diagnostic measured Node/Express
`18,658.9 req/s`, VJ source `2,385.4 req/s`, and VJ native/AOT
`45,695.6 req/s`. No general throughput credit is assigned: the remaining
source-tier gap is still dominated by continuous managed handler execution,
string processing, and VM frame/value transitions. Formatter is independent
and was not run.

### Mid-tier coverage RED checkpoint — 2026-08-29

The existing VJ SSA/mid-tier is not equivalent to V8 Maglev coverage yet. A
real two-round c16 listener run with `VJ_VM_MID_TIER=1` completed its requests,
but measured VJ source at `930.5 req/s` against Node/Express at `18,588.3
req/s`. The source trace shows `std.array.getAt` at `4096` executions and
`3949` child executions, with stable call sites still not inlined and zero
deoptimizations. This identifies a tier-topology/coverage problem: compiled
functions still call through the baseline invocation boundary instead of
forming one continuous managed handler region. The mid-tier remains
experimental and receives no product credit. Formatter is independent and
was not run.

### Array index ownership checkpoint — 2026-08-29

`std.array.getAt` now lowers through `arr[index]` after an explicit negative
index guard. This preserves its existing API contract while sharing the
language's `BC_A_GET` / `IR_ARRAY_GET` path across VM and AOT. The rebuilt
artifact passed Express stress and C++20 runtime acceptance (`7277/7277`).

The controlled two-round c16 listener sample measured Node/Express at
`18,417.9 req/s`, VJ source at `2,676.5 req/s`, and VJ native/AOT at
`46,288.8 req/s`. Therefore the wrapper removal does not explain the large
source-vs-Node gap: the dominant issue is still per-request VM execution
overhead—managed values, frame transitions, and repeated child activations.
This checkpoint receives no general throughput credit. Formatter is
independent and was not run.

### Linux x86_64 container listener checkpoint — 2026-08-29

The repository-provided Ubuntu 22.04 release container built the host-shaped
`x86_64` ReleaseFast artifact far enough to produce the runnable `vj` binary
and all runtime libraries. Because the Docker host is arm64, this is an
`linux/amd64` emulation diagnostic, not native x86_64 release evidence.

The first direct launch correctly failed closed when the isolated SQLite schema
was not migrated. After running `vjblog/migrate.vj` and staging optional
backends under the formal `lib/vj/` package layout, the API listener started
and `GET /api/posts?page=1` returned HTTP 200 with the seeded post. The root
path `/` returned HTTP 404, which is expected for the API-only process. The
container's complete `install-vj-release` graph remains blocked by existing
auxiliary-tool link failures (`vjc`, `vjbuild`, `vjfmt`, `vjdoc`); this is open
release/build debt and was not hidden by the successful main `vj` listener
probe. Formatter is independent and was not run.

### Route metadata fast-path diagnostic — 2026-08-29

The Express router now records a narrow terminal `/:param` route shape during
registration and reuses that metadata for matching and parameter extraction;
all other route forms continue through the general matcher. The rebuilt VJ
artifact passed `zig build test-express-stress`. In the same two-round c16
listener diagnostic, VJ source measured `2,646.7 req/s`, Node/Express
`18,660.1 req/s`, and VJ native/AOT `45,554.6 req/s`, with successful request
completion. This is directional evidence for one route shape only; it is not a
controlled general Node comparison and does not close the source/VM
competitiveness gap. Formatter is independent and was not run.

### Baseline child-plan A/B diagnostic — 2026-08-29

Sequential c16/300-request listener runs measured source VJ at `2,356.9
req/s` with child plans disabled and `2,369.0 req/s` with them enabled. The
sample is one round per condition and is not credited as a performance gain;
the result points away from plan lookup as the main source/Node gap. The
parallel trial was rejected because both children contended for the fixed
benchmark ports before readiness. Formatter is independent and was not run.

### Integer predicate inlining diagnostic — 2026-08-29

The baseline compiler now directly emits a guarded result for narrow
integer-only comparison leaf functions on x86_64 and arm64. The focused tests
pass, but the same-shape two-round c16 listener run measured VJ source at
`2,633.7 req/s`, below the preceding `2,653.1 req/s` diagnostic. This is within
run variance and receives no performance credit; it confirms that small leaf
predicate activation is not the dominant source/Node gap. Formatter is
independent and was not run.

### Direct baseline steady-state entry — 2026-08-29

The source VM worker now bypasses the native-tier promotion controller after a
validated baseline plan is resident and native-tier promotion is disabled. The
new C++20 entry and Express stress suite pass. A same-shape two-round c16
listener diagnostic measured VJ source at `2,653.1 req/s`, compared with
`2,646.7 req/s` immediately before the change; this is within diagnostic noise
and is not credited as a general performance gain. This confirms the control
path is correct, but the dominant per-request child activations and managed
frame/value boundaries remain. Formatter is independent and was not run.

### VM worker cached-tier diagnostic — 2026-08-29

After the VM native-worker loop began reusing a validated
`VjBaselineChildPlan` for its stable closure handler, a freshly rebuilt Debug
artifact completed the existing two-round c16 shape workload with all HTTP
requests successful. The diagnostic means were Node/Express `18,113 req/s`, VJ
source `1,793 req/s`, and VJ native/AOT `44,974 req/s`; VJ source readiness was
`369.7 ms`. This is not a controlled pre/post comparison because the earlier
run used a different process state and the Node control also varied, so no
performance credit is assigned. It confirms that cached tier metadata does not
close the source/AOT split; continuous VM-owned handler-region execution
remains the next owner task. Formatter is independent and was not run.

### VJBlog AOT bootstrap probe checkpoint — 2026-08-30

The VJBlog API readiness probe was audited against the actual AOT entry path.
`validateBlogApplication()` previously performed five independent table-existence
queries and four independent row-count queries before calling `listen()`. The
probe now uses one schema-inventory query plus one conditional aggregate-count
query; the native API artifact was rebuilt and the real JWT HTTP integration
passed all authentication, refresh-rotation, logout, CORS, and admin-route
checks.

This is a VJBlog bootstrap fix, not yet an engine-level Node comparison. A fresh
post-migration AOT trace recorded `native.runtime.init` at `0.130 ms`,
`native.auto_handlers.begin/end` at `0.133/0.135 ms`, and
`native.listener.ready` at `217.108 ms` (listener call `1.537 ms`). A minimal
AOT Express `listen()` fixture reached its listener in `1.827 ms` with a
`0.714 ms` listener call. The generated auto-handler setup is therefore not
the bottleneck; the remaining roughly 217 ms is in VJBlog's application body
after generated setup, covering its configuration/schema/app/router path, not
libhv socket setup. The next Node-derived owner is a validated
application/module snapshot or cache; formatter is independent and was not
run.

### Cached execution-image and standalone-host checkpoint — 2026-08-30

The generic `vj run` path no longer disables its validated linked-bytecode
cache when `VJ_VM_NATIVE_TIER=1` is enabled. Native promotion is a lazy
hot-function decision and must not force source parsing, semantic analysis,
IR generation, or module compilation during process startup. A clean two-run
probe with the same cache and native-tier flag completed successfully: the
first run built its split image in about `575 ms`; the second run reported
`Reusing cached bytecode` and completed in about `165 ms`, with no source
compiler phases.

The local VJBlog launchers now invoke `bin/vj-server <artifact>
--package-root` for the backend, while `bin/vj` remains the explicit owner of
migration and compiler-service operations. The real linked VJBlog server gate
passed with listener readiness at about `97 ms` internally and process-to-health
at about `227 ms`; artifact load was `19.7 ms`, VM creation `0.44 ms`, module
initialization `14.8 ms`, and listener setup `4.3 ms`. This proves the serving
path is separated from the compiler host, but does not yet close the remaining
runtime/module initialization gap or establish a Node-equivalent full VJBlog
comparison. A serialized VM/application startup image remains open.
The aggregate-pack regression gate now repeats this contract with
`VJ_VM_NATIVE_TIER=1` and passes without re-entering semantic analysis.
Formatter is independent and was not run.

### Native-link self-containment correction — 2026-08-30

The native executable parity gate initially failed because `vj_native_net.cpp`
called the compiler-host `startup_trace_runtime_event` symbol. Emitted native
programs intentionally link only the private native runtime archive, so that
symbol is outside their ownership boundary. The call now uses the archive's
native C trace ABI instead. After rebuilding the artifact, the full
VM/native parity matrix passed all 19 fixtures with identical exit status,
stdout, and stderr; `zig build test` also passed, including the 275-test native
pipeline. This is a link-boundary correctness fix, not a startup or throughput
credit. Formatter is independent and was not run.
# Root-cause benchmark correction — 2026-08-30

The controlled native-tier benchmark was repaired so linked `.vjbc` execution
also emits the common `VJ_VM_STATS_FILE` diagnostic contract from
`application_runner`. A three-run macOS arm64 sample with the packaged lane
using its production-like default baseline tier now separates the runtime
tiers: Node.js cold/hot process elapsed time was `21.7–25.6 ms` /
`22.1–22.9 ms`; VJ source/VM was `624.3–631.9 ms` / `1198.1–1210.7 ms`;
VJ native-tier execution was `618.7–629.0 ms` / `1108.1–1111.2 ms`; and the
packaged bytecode artifact was approximately `72 ms` / `178 ms`. A previous
packaged run with baseline tier explicitly disabled measured `645–661 ms` for
the hot lane and is retained only as a diagnostic control.

The startup trace attributes the source cold path primarily to semantic
interface-pack loading (`about 172–178 ms`) and module-pack planning/materialization
(`about 106–109 ms`), while packaged artifact loading and VM creation are each
sub-millisecond to low-single-digit millisecond work. The packaged hot path is
still dominated by top-level bytecode execution. These measurements establish
the remaining gap as compiler/startup-state and managed-runtime execution work,
not formatter work and not primarily the interpreter dispatch loop. Enabling
the existing lazy baseline tier materially reduces packaged hot execution, but
the remaining gap still requires stronger native managed-call coverage and
optimizing-tier code generation. A real V8-
style restored heap/application state and broader native managed-call coverage
remain open; this is evidence, not a Node-parity claim.

The baseline compiler now recognizes one additional V8-like inline shape:
direct zero-argument immutable integer-constant returns. It is covered by the
real baseline gate and reduced the packaged hot fixture from about `178 ms` to
`176 ms` in a one-run measurement. The small effect confirms that the dominant
cost is the caller's loop/OSR and tagged runtime boundary, so this shape is a
validated tier capability rather than a claim of broad performance parity.

### Configuration-cache boundary checkpoint — 2026-08-30

VJBlog request handlers previously reconstructed `BlogConfig` on every request,
including environment reads, path normalization, and JWT configuration
materialization. The standard environment boundary now exposes a monotonic
mutation generation, and VJBlog caches the immutable configuration until that
generation changes. This preserves explicit `env.set(...)` behavior while
removing repeated configuration work from the request path. A real source-mode
VJBlog listener run completed `30/30` requests with HTTP 200, about `1,491`
requests/s, p50 `8.06 ms`, and p95 `11.77 ms`.

This is a valid application execution improvement, not Node parity credit. The
same run still spent about four seconds reaching readiness because its cold
development lane rebuilt 51 application modules. The next engine owner remains
the managed request/response ABI and a continuous optimizing region; startup
snapshot work and steady-state execution must continue as separate lanes.
Formatter remains independent and was not run.

### Native request-shape lookup checkpoint — 2026-08-30

The native HTTP lazy-frame path now caches the immutable `Request` shape id per
owner thread, and the legacy full typed-request path caches both `Request` and
`RequestRoute` ids. The first lookup still registers and resolves metadata; a
missing id is retried rather than permanently cached. This removes repeated
introspection-registry lookups from the request hot path without weakening the
shape guard or lazy-field semantics. Debug and ReleaseFast builds both passed.

No isolated throughput credit is assigned yet: the next required evidence is an
alternating real-listener before/after run with identical artifact and database
state. Formatter remains independent and was not run.

### Owner-local HTTP request-context recycling checkpoint — 2026-08-30

The native HTTP path now separates listener ownership from one-shot
`NativeRequestFrameContext` records. Completed typed request frames return to a
bounded thread-local pool only after the frame release callback has run; all
borrowed transport views and managed value handles are cleared before reuse,
and pool overflow uses ordinary destruction. This follows libuv's
handle/request lifetime model and removes repeated context allocation and
capacity growth from the common keep-alive path. Debug and ReleaseFast builds,
the C++20 runtime suite (`7417/7417`), and a real ReleaseFast VJBlog listener
(`30/30` HTTP 200, graceful shutdown) passed. The one post-change sample was
`758.8 req/s` at c1 and `766.4 req/s` at c16, so no isolated throughput credit
is assigned without an alternating identical control. The earlier `94.6
req/s` sample used a stale API executable and is excluded from evidence. The
managed Request/Response ABI and a
continuous optimizing region remain the primary performance owners; formatter
is independent and was not run.

### Single-query public pagination projection checkpoint — 2026-08-30

The VJBlog public posts handler now obtains the page and total count from one
SQLite query through `COUNT(*) OVER()`, eliminating the preceding separate
count-query/result boundary while preserving page clamping and the public JSON
contract. A rebuilt ReleaseFast listener returned `30/30` HTTP 200 responses at
c1 and c16, and the C++20 runtime suite passed `7280/7280`. This is a
correctness and architecture checkpoint only; no isolated throughput credit is
assigned until an alternating identical before/after listener run. The generic
managed Request/Response ABI and route-plan fallback remain open. Formatter is
independent and was not run.

### Managed transport policy epoch cache — 2026-08-30

The VJBlog transport guard now treats `VJBLOG_CORS_ORIGIN` and `VJ_ENV` as
process configuration. It normalizes them once per `std.env.generation()` and
reuses stable policy cells until an explicit environment mutation invalidates
the epoch. Origin, HTTPS, body-size, and rate-limit decisions are unchanged.
The rebuilt O2 API and real JWT listener integration passed. This is a
managed-policy lowering, not Node-parity credit; generic Request/Response
representation and business work remain the dominant owners. Formatter is
independent and was not run.

### Mid-tier admission failure checkpoint — 2026-08-30

An isolated c1/100 middleware run with the existing `VJ_VM_MID_TIER=1` switch
was traced instead of treating the switch as a performance result. The source
lane fell to about `240 req/s`; the native lane reached about `10.6k req/s` but
paid about `1.0 s` application readiness. The tier trace shows
`stdlib/express/router.vj::matchRouteInfo` synchronously compiling about
`902KB` of machine code in `50.1 ms` after only twelve invocations, then
deoptimizing on its first OSR execution with `guard_failure_call`. This proves
the current controller compiles large, unstable regions on the request owner
thread. The experiment receives no performance credit and the opt-in mid-tier
must not become the product default until admission is feedback-stable and
compilation is decoupled from the event-loop owner. This is the direct root
owner of the observed mid-tier regression, not a transport or formatter issue.

### Mid-tier publication-boundary fix checkpoint — 2026-08-30

The mid-tier compiler now rejects any machine-code buffer that reaches the hard
256 KiB publication budget, including the exact-boundary case, at the final
code-object publication boundary. Debug and ReleaseFast builds passed, and the
focused VM suite passed `161/161`. A freshly rebuilt ReleaseFast c1 middleware
probe completed `30/30` HTTP 200 requests; `createRequest` and `matchRouteInfo`
now emit `mid_tier_rejected` with `machine_code_budget_exceeded` instead of being
installed and deoptimized on the owner thread. The probe measured about
`8,890 req/s` native middleware versus `2,618 req/s` Node Express in this small
sample, but no Node-parity or steady-state credit is assigned from one round.
The remaining gap is feedback-stable admission and non-owner-thread optimizing
compilation. Formatter remains independent and was not run.

### Asynchronous mid-tier promotion checkpoint — 2026-08-30

Large mid-tier candidates now use an immutable feedback snapshot and compile on
a worker thread; the VM owner thread only schedules, polls, publishes, or
destroys the resulting code object. A freshly rebuilt ReleaseFast c1 middleware
listener completed `30/30` HTTP 200 responses with no readiness timeout. The
trace records `mid_tier_scheduled` followed by owner-side
`mid_tier_rejected_async` for both `createRequest` and `matchRouteInfo`, with
`machine_code_budget_exceeded` and no executable oversized object published.
The current implementation has one pending promotion, so it proves the
owner-safe handoff but not queue throughput or parallel compilation. Formatter
remains independent and was not run.

### Feedback-stable owner-thread admission checkpoint — 2026-08-30

The VM tier controller now applies feedback stability and a bytecode-size
budget before attempting mid-tier compilation on the event-loop owner thread.
Megamorphic/high-miss feedback is rejected, and large functions are rejected
with `owner_thread_bytecode_budget_exceeded`; they are not synchronously handed
to the current optimizer. A freshly rebuilt ReleaseFast c1 middleware listener
completed `30/30` HTTP 200 requests, with `createRequest` and `matchRouteInfo`
both rejected before compilation. The sample measured about `10,298 req/s`
native middleware, `1,484 req/s` source VJ, and `2,706 req/s` Node Express.
This is a safety/admission checkpoint, not a parity claim: the remaining work
is a real background optimizing compiler queue and continuous managed-region
optimization. Formatter remains independent and was not run.

### Baseline entry metadata cache checkpoint — 2026-08-30

The generic closure-call boundary now caches the validated baseline entry
metadata on `VjFunction`: installed code identity, slot count, local count, and
bytecode entry offset. Source calls reuse this metadata after the existing
function/module/code identity checks instead of rescanning the bytecode function
table on every call. Native-tier promotion and feedback collection remain
authoritative while the baseline entry is cold; invalid or replaced entries
still fall back to the original dispatcher. The focused direct-call regression
passed `1/1`, and the complete VM suite passed `167/167` on macOS Debug.
This is a call-boundary reduction derived from V8 feedback-entry reuse, not
evidence of continuous managed Request/Response optimization or Node parity.
Formatter remains independent and was not run.

### Dynamic integer leaf arity expansion checkpoint — 2026-08-30

The generic monomorphic dynamic-call inline boundary now also accepts a
bounded two-argument integer leaf (`local0 op local1`) in addition to the
existing one-argument forms. The same-module function/closure target guard is
retained and unstable, cross-module, native, or unsupported targets continue
through the known-target path. The focused dynamic-call graph regression and
complete VM suite passed (`1/1` and `167/167`) on macOS Debug. This expands
the feedback-driven execution surface but provides no VJBlog throughput or
Node-parity credit without an alternating real-listener A/B. Formatter
remains independent and was not run.

### Typed error middleware and route-plan ownership checkpoint — 2026-08-30

The native middleware planner now validates typed error middleware against the
existing three-aggregate, void-return ABI and invokes the cached target with
`(HttpError, Request, Response)`. Static two-argument frame/sink decision
sidecars are also accepted by the error state machine. Route-level managed
middleware with observable state is excluded from the frame plan and remains
owned by the canonical dispatcher; only verified frame/sink route middleware
may be claimed by the native plan. Native error serialization now includes the
canonical empty `details` object.

Evidence: `zig build` passed; the real native listener gate
`make check-native-http-middleware-plan` passed, including fast continuation,
observable route middleware ordering, response short-circuit, HTTP 418 error
middleware, and the exact JSON response contract. Formatter is independent
and was not run. This closes a correctness/ownership slice, not a Node
throughput or full managed-region parity claim.

### Startup architecture reset: bytecode container is not a V8 startup snapshot — 2026-08-30

The previous optimization sequence reduced several local costs, but it did not
remove the dominant repeated work in the application-start path. The current
`.vjimg` format is only a validated container around serialized linked
bytecode: `vj_startup_image_read_module()` maps/deserializes the payload, after
which `vj_application_run_linked_artifact()` still creates a new VM, loads the
module, and executes every linked module initializer through
`run_initializers()`. It therefore cannot claim V8-style startup-snapshot
semantics.

This distinction is now an explicit architecture gate:

| Layer | Current VJ behavior | Node/V8 model | Consequence |
|---|---|---|---|
| Compile cache | linked bytecode / `.vjimg` payload | code cache reduces parse/compile work | does not remove VM or initializer work |
| Runtime state | reconstructed on every process start | startup snapshot restores prepared heap/context state | repeated module setup remains VJ's primary startup debt |
| Entry boundary | normal module initializer path | dedicated deserialize-main after snapshot restoration | no safe separation between build-time and runtime-only effects |
| External state | not represented in the image | external resources are injected after restore | snapshot work must be relocatable and reject sockets/files/credentials |

Node's official SEA contract distinguishes startup snapshots from code cache
and defines a separate deserialize-main boundary; V8 likewise treats
serialized code cache and prepared heap snapshots as different mechanisms.
The current startup measurements therefore do not indicate that the remaining
gap is a formatter, middleware, or single-call optimization problem.

The next architecture-owned work is `VJ-ENG-B12`: introduce a versioned,
target-qualified startup-image format with a relocatable prepared state
section, an explicit build-time-safe initializer policy, and a
deserialize-main entrypoint. The first implementation must reject modules that
capture process-local resources rather than serializing raw pointers or
silently skipping initializers. No Node-parity credit is assigned until the
same real VJBlog application is measured with and without the prepared image
over alternating cold/warm rounds. Formatter remains independent and was not
run.

### Startup-image capability boundary checkpoint — 2026-08-30

Version 1 startup images now explicitly declare
`VJ_STARTUP_IMAGE_FLAG_LINKED_BYTECODE`. The reader rejects the reserved
`PREPARED_STATE` capability and all unknown or missing payload capabilities
with `VJ_STARTUP_IMAGE_UNSUPPORTED_PAYLOAD`; it cannot silently deserialize a
future prepared-state image as ordinary bytecode. `zig build`, the complete
VM suite (`167/167`), and `git diff --check` passed. This is a safety and
format-contract checkpoint only: the image still does not contain a prepared
VM/GC/module state and receives no startup-performance credit. Formatter is
independent and was not run.

### Relocatable primitive-state codec checkpoint — 2026-08-30

The runtime now has a first state codec for null, bool, inline-int, double,
and string values. It serializes names and value bytes and allocates restored
strings in the current VM; it never persists `VjValue` pointer bits. Boxed
integers, objects, arrays, functions, closures, and native handles fail closed.
Compilation passed with `zig build` and formatter was not run.

The codec is now connected to the prepared-image runner through an explicit
restore boundary. The runner loads and publishes the canonical module, runs
its normal initializers, then restores only the serialized existing global
bindings; malformed, unsupported, and cross-target images fail closed. The
build pipeline still does not generate a prepared application image, and this
ordering is not yet the final deserialize-main contract. No startup or Node
parity credit is assigned.

The primitive codec now accepts an explicit application/module global selector.
The all-globals API remains strict; unsupported builtin, function, closure, or
native/resource bindings are not silently skipped. This establishes the state
ownership contract required before v2 restore, but does not yet provide a
prepared image or startup-speed credit.

### Prepared-image runner restore checkpoint — 2026-08-30

The production `application_runner` now recognizes the v2 prepared image,
accepts v1 only through the explicit bytecode-only reader, and permits fallback
only when the image is actually v1. A recognized v2 image that is corrupt,
cross-target, or otherwise invalid cannot be reinterpreted as bytecode. After
canonical module loading and initializer execution, the runner restores the
relocatable state blob into the fresh VM and records a separate
`startup.state.restore` trace phase. The prepared image is still not generated
by the normal build command and the restore currently precedes the future
deserialize-main hook, so no startup-performance credit is assigned.

### RequestFrame metadata lazy-load checkpoint — 2026-08-30

`NativeRequestFrameContext` no longer parses and copies path, query, protocol,
hostname, forwarded IP, and original URL during every request-frame
construction. Those values are now computed once, on the first access to a
field that requires them; the existing fixed frame, borrowed transport
buffers, and owner-local recycle path remain unchanged. This follows the
low-level HTTP principle of deferring work until a consumer needs it, but it
does not yet make ordinary managed Request handlers a native frame ABI.

`zig build`, the C++20 runtime suite (`7443/7443`), and the VM suite
(`167/167`) passed on macOS arm64. The full aggregate still has unrelated
W15 native-pipeline failures around `__vj_prepare` LLVM symbol availability,
so no broad performance credit is assigned. Formatter was not run.

### LLVM compiler-generated lifecycle symbol checkpoint — 2026-08-30

The LLVM builtin mapper previously treated every underscore-prefixed call as
a runtime builtin. That incorrectly rewrote compiler-generated startup hooks
such as `__vj_prepare` to `vj__vj_prepare`, blocking native re-export and
startup-image compilation. The mapper now keeps `__vj_*` symbols on the
ordinary module-local LLVM function path, alongside the existing lambda and
binding-generated symbols.

`zig build` and `zig build test-vj-language-contract` passed, including the
native re-export contract and the 275-test native pipeline. Formatter was not
run. This restores native correctness evidence; it is not a performance
claim.

### Prepared-image CLI entry and restore-order checkpoint — 2026-08-30

The `.vjimg` artifact is now routed through the canonical linked-artifact
runner when invoked with `vj run`; it is no longer misclassified as VJ source
and sent through parsing/semantic analysis. A real macOS arm64 run of a v2
prepared image produced only the restored `42` result, while the ordinary
initializer's `source-main` side effect did not execute. The trace recorded
`module.initialize.skipped`, `startup.state.restore`, and
`deserialize-main` in that order. `zig build` passed. This proves the CLI and
restore-order boundary, not a complete V8 heap snapshot or a Node startup
parity claim; the prepared state is still primitive-only and real VJBlog
cold/warm A/B remains open. Formatter is independent and was not run.

### VJBlog native-versus-VM root-cause checkpoint — 2026-08-30

The two-round source run confirms persistent module-cache reuse: readiness fell
from `3783 ms` cold to `104 ms` warm, while request p95 stayed near `1.1 ms`
and throughput near `2490 req/s`. The cold gap is compilation/graph
materialization, not request dispatch.

The native route-plan diagnostic covers real `/health` and `/api/posts`
handlers with the frame ABI. Frame preparation was about `0.01 ms`, app
middleware about `0.6–1.0 ms`, and route handlers about `0.7–1.3 ms`. Native
VJBlog still measured about `174–183 req/s` with request p95 around `6–14 ms`,
so the remaining native gap is after route-plan lookup: managed middleware or
handler execution, response completion scheduling, or business-result
materialization. The existing HTTP fixture does not exercise this path.

The database hypothesis is narrowed rather than accepted: `std.db.connect()`
already maps non-memory URLs to a runtime URL-keyed pool, and statements are
already cached. The next task is to instrument database acquire, query/row
materialization, VJ value/JSON encoding, and response commit boundaries, then
fix the largest measured boundary. No database-pool credit is assigned
without that evidence. Formatter remains independent and was not run.

### Native VJBlog database-boundary profile — 2026-08-30

With `VJ_DB_PROFILE=1` on the real native VJBlog workload, 20 connection
acquisitions took `0.797 ms` total, 28 queries took `0.561 ms`, 82 result
advances took `0.537 ms`, and string/integer extraction took `0.044 ms` total.
The same run reported native HTTP dispatch at `1.744 ms` average and response
transport at `0.021 ms` average, while the client-side p95 was `7.108 ms`.
This rules out SQLite as the primary explanation for the native application
gap. The next measurement must cover VJ/native dispatch scheduling, logging,
JSON/object materialization, and the time from response commit to client
completion. The profile is opt-in and formatter was not run.

### Native VJBlog startup and response profile — 2026-08-30

The real native artifact was rerun with the startup trace and JSON profile.
The process reached the listener in `40.262 ms` and the application dispatcher
in `54.613 ms`; the benchmark's health-complete readiness was `108.655 ms`.
The earlier `1.13 s` result was a one-off cold process/filesystem observation,
not the stable runtime startup cost.

Across 31 JSON responses, all 31 used the existing JSON-wrapper fast path;
there were zero VJ-object-to-yyjson conversions. JSON stringification averaged
`0.003378 ms`. Native HTTP dispatch averaged `1.811 ms`, reply transport
`0.020 ms`, while client p95 was `6.881 ms`. This rejects JSON tree cloning as
the current native VJBlog bottleneck. The remaining gap is chiefly runtime
dispatch/managed execution versus Node's already-initialized V8 process and
the client-to-completion interval; the benchmark must not mix these into a
single compiler or HTTP claim. Formatter remains independent and was not run.

The first equivalent Node control (Node `http` + `node:sqlite`, same database
and same three-request sequence) measured `4003 req/s` with client p95
`0.395 ms`; VJ native measured `215 req/s` with client p95 `7.043 ms`.
The control uses the same window-count SQL as VJBlog, so this is now a real
runtime/application-path gap rather than a generic Express-fixture result.
Making VJBlog request logging configurable and disabling it for the fair A/B
raised VJ native only to `239 req/s` and p95 `6.135 ms`. Logging is therefore
material but not the root cause. The request profile still shows roughly 158
boxed values, 22 arrays, and 25 objects reclaimed per request; request-local
allocation/lifetime and managed dispatch remain the primary owning boundary.

### Endpoint-isolated native VJBlog checkpoint — 2026-08-30

The benchmark now accepts `BENCHMARK_WORKLOAD_PATHS` so the mixed workload does
not hide endpoint ownership. On the same isolated database and one-client
ReleaseFast listener, native `/api/posts` reached `386 req/s` with p95
`2.710 ms`, while the equivalent Node control reached `3669 req/s` with p95
`0.439 ms`. Native `/health` reached `490 req/s` with p95 `2.166 ms`, and
native `/api/metadata` reached only `119 req/s` with p95 `8.999 ms`.

The first string-pool nursery experiment was correctness-safe but did not
improve the mixed result (`239` to `235 req/s` in single-round measurements),
so string allocation alone is rejected as the primary cause. The owning
investigation remains the complete Request/Response managed-value path and
request-scope root/teardown protocol; the next nursery must be bump/reset-based
for the whole request region, with measured promotion at escape boundaries.
Formatter remains independent and was not run.

### Process configuration cache-hit boundary — 2026-08-30

`vjblog/config/app.vj::configForRuntime` now checks the environment generation
and default-root cache before reading and normalizing package/root environment
variables. This makes process configuration behave like initialized Node
module state on steady-state requests while preserving environment-generation
invalidations. `zig build` passed, and the rebuilt module-pack run reused all
`55` module caches on the second invocation. No throughput credit is assigned;
the managed Request/Response call graph remains the primary owner. Formatter
remains independent and was not run.

### O2 AOT steady-state root-cause revalidation — 2026-08-30

The VJBlog API was rebuilt through `vjblog/scripts/build-api.mjs` and the
compiler reported `Opt: O2`; this removes the hypothesis that the API
benchmark was accidentally using an O0 artifact. Two identical native rounds
of 30 requests at concurrency 1 completed `30/30` HTTP 200 responses with
graceful shutdown: cold-cache `1247.1 req/s`, p95 `0.901 ms`, and warm-cache
`1280.9 req/s`, p95 `0.835 ms`. Native dispatch averaged `0.643–0.650 ms`,
while each request still recorded `665` boxed values and `539` stored roots;
30 requests reclaimed `2304` boxed values, `448` arrays, and `404` objects.

This confirms that the remaining gap is not API compiler optimization level,
route lookup, database, JSON encoding, or transport. The next owning slice is
whole-handler typed lowering and elimination of per-request managed boxing;
the benchmark does not claim Node parity. Formatter remains independent and
was not run.

### Native build cache-frontier audit — 2026-08-30

The second identical `npm --prefix vjblog run build:api` invocation confirmed
that the native object/link cache is working: native time fell to `537.2 ms`
for `api` and `241.0 ms` for `migrate`. However, the compiler still repeated
Phase 1 parsing, Phase 2 semantic analysis, and Phase 3 IR generation; `api`
still spent `2296.2 ms` in code generation before the cached native stage.
This is the actual reason the toolchain does not yet behave like Node loading
prebuilt V8/runtime state. The next foundation task is a validated native
artifact manifest/cache that can be checked before frontend materialization,
including transitive module identities and runtime/compiler ABI identity.
Formatter remains independent and was not run.

### Native executable artifact cache — 2026-08-30

The generic native compiler now caches the final executable under the existing
fingerprinted cache namespace and restores it before LLVM metadata/codegen or
link work. The first rebuilt O2 API/migration pair populated the cache; an
identical second pair still repeated parsing, semantic analysis, and IR
generation but reduced the native stage to `3.8 ms` for `api` and `3.6 ms` for
`migrate` (from `3020.0 ms` and `537.2 ms`). The cache is disabled when a
metadata sidecar is requested because that sidecar is an independent output.

This closes native executable/link reuse, not the complete Node-style
precompiled startup image: the next foundation slice must validate the
artifact manifest before frontend materialization and include all transitive
runtime/compiler ABI inputs. No VJBlog/VJ Express code was changed for this
slice. Formatter remains independent and was not run.

### Frontend artifact-manifest cache frontier — 2026-08-30

The compiler now writes a conservative `.vjmanifest` beside optimized native
executables and validates it before parsing the entry source. The manifest
binds the output to the compiler identity, optimization/target/debug mode,
stdlib identity, CLI inputs, and every recorded source-module content hash.
After rebuilding the compiler, the first real `npm --prefix vjblog run
build:api` populated the API and migration manifests; the identical second
invocation printed `Cache: native artifact hit` for both outputs and emitted
no Phase 1/2/3 lines. This proves the frontend cache frontier on macOS arm64.

The validation is intentionally conservative and is not yet a V8 startup
image: runtime ABI inputs beyond the compiler identity, dependency search
configuration, and prepared heap/module state still require explicit identity
and restore contracts. No VJBlog/VJ Express source was changed. Formatter
remains independent and was not run.

### Node/V8 mechanism alignment audit — 2026-08-30

The primary references are the official Node.js/V8 and libuv descriptions,
not a generic benchmark analogy:

- Node's startup snapshot runs application initialization during preparation,
  restores it in the final process, and enters through a dedicated deserialize
  main function. Its snapshot loader rejects incompatible binary/platform
  identities and V8 flags. VJ has the versioned `.vjimg` container and an
  explicit `__vj_deserialize_main` boundary, but still lacks a real VJBlog
  prepared-image equivalence and cold-listener measurement.
- V8 Sparkplug is a low-cost baseline compiler that removes bytecode operand
  decoding and dispatch overhead while deferring complex semantics to shared
  builtins. VJ's baseline tier has the compatible frame/OSR shape, but its
  admission, compilation cost, and persistence have not yet been proven on
  the managed HTTP region.
- V8 Maglev uses a compact SSA/CFG middle tier between baseline and the
  optimizing compiler. VJ has a mid-tier compiler and background worker, but
  feedback-stable admission, owner-thread installation, deoptimization, and
  request-path benefit still require a focused contract.
- libuv keeps blocking or CPU-heavy work off the loop thread and returns the
  completion callback to the loop owner. VJ's event-loop and task paths need
  the same owner-thread boundary for database/CPU work; native HTTP dispatch
  must not hide blocking managed work inside the listener callback.

These references explain why local handler tweaks have not closed the gap:
the missing work is execution-tier ownership, stable feedback, and prepared
state reuse. The next foundation work is generic and must not add VJBlog-only
special cases.

### Stage12.33 P3-01 database blob-value Option boundary — 2026-08-31

The blob-value contract is recorded in
[`vj-runtime-option-result-database-blob-value-contract-2026-08-31.md`](../../design/vj-runtime-option-result-database-blob-value-contract-2026-08-31.md).
`std.db.getBlobResult` now exposes `Option<any>` carrying first-class
`std.bytes`: non-empty bytes and empty bytes are both `Some`, while SQL NULL,
invalid result/column handles, and allocation failure are `None`.

The direct VM/native fixture passed real SQLite non-empty, empty, NULL,
invalid-column, and invalid-result cases; the database inventory check passed
with 41 public functions and the checked builtin registered in LLVM. The VM
and native paths copy the driver-owned blob into their respective managed or
native bytes owners before releasing the driver allocation. This closes only
the blob-value matrix cell; package, cancellation/fatal-error, and aggregate
P3-01 evidence gates remain open.

### Stage12.34 P3-01 package manifest Result boundary — 2026-08-31

The package manifest contract is recorded in
[`vj-runtime-option-result-package-manifest-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manifest-contract-2026-08-31.md).
`package_load_manifest` now returns a structured `VJPackageLoadResult`: valid
manifests return `NONE` plus the arena-owned package, while missing files,
invalid arguments, read failures, malformed/truncated manifests, and allocation
failures are classified explicitly. Partial manifests are rejected and all
package-manager callers consume the explicit result value.

`zig build test-package` passed the 36/36 package/lockfile tests and 53/53 CLI
tests, including the positive version-before-name case and negative missing,
truncated, and invalid-argument cases. This closes only the package
manifest-load matrix cell; remaining package boundaries, cancellation/fatal
error expansion, and the aggregate P3-01 evidence gate remain open. Because
this is a C++ package-tool API with no VJ stdlib exposure, VM/native VJ fixture
evidence is not applicable to this cell.

### Stage12.35 P3-01 package manifest save Result boundary — 2026-08-31

The package manifest save contract is recorded in
[`vj-runtime-option-result-package-manifest-save-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manifest-save-contract-2026-08-31.md).
`package_save_manifest` now returns a structured `VJPackageSaveResult`:
successful writes return `NONE`, while invalid arguments, open failures, and
write/close failures are classified explicitly. The owning callers inspect
the error state directly and no boolean compatibility path remains.

`zig build test-package` passed the 38/38 package/lockfile tests and 54/54 CLI
tests, including save/load round-trip and invalid-argument/missing-parent
negative cases. This closes only the package manifest-save matrix cell;
remaining package boundaries, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. Because this is a C++ package-tool
API with no VJ stdlib exposure, VM/native VJ fixture evidence is not applicable
to this cell.

### Stage12.36 P3-01 package lockfile load Result boundary — 2026-08-31

The package lockfile load contract is recorded in
[`vj-runtime-option-result-package-lockfile-load-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-lockfile-load-contract-2026-08-31.md).
`lockfile_load` now returns a structured `VJLockfileLoadResult`: valid
lockfiles return `NONE` plus the arena-owned value, while missing files,
invalid arguments, open failures, malformed fields, and allocation failures
are classified explicitly. Package names, semantic versions, sources,
integrity values, and dependency lists are validated before returning.

`zig build test-package` passed the 39/39 package/lockfile tests and 54/54 CLI
tests, including dependency-graph loading and missing, malformed, and
invalid-argument negative cases. This closes only the package lockfile-load
matrix cell; remaining package boundaries, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open. Because this is a C++
package-tool API with no VJ stdlib exposure, VM/native VJ fixture evidence is
not applicable to this cell.

### Stage12.37 P3-01 package lockfile save Result boundary — 2026-08-31

The package lockfile save contract is recorded in
[`vj-runtime-option-result-package-lockfile-save-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-lockfile-save-contract-2026-08-31.md).
`lockfile_save` now returns a structured `VJLockfileSaveResult`: successful
writes return `NONE`, while invalid arguments, open failures, and write/close
failures are classified explicitly. Package-manager install and update
propagate a save failure through their existing error channel.

`zig build test-package` passed the 39/39 package/lockfile tests and 54/54 CLI
tests, including the dependency-graph save/load round-trip. This closes only
the package lockfile-save matrix cell; remaining package boundaries,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package-tool API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.38 P3-01 package init Result boundary — 2026-08-31

The package initialization contract is recorded in
[`vj-runtime-option-result-package-init-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-init-contract-2026-08-31.md).
`pm_init` now returns `VJPackageInitResult` with explicit `NONE`,
`INVALID_ARGUMENT`, `ALLOCATION_FAILED`, and `SAVE_FAILED` states. Successful
initialization returns the arena-owned package through `value`; allocation
failure and manifest-save failure are distinct; and the CLI consumes the
structured result and its diagnostic directly.

`zig build test-package` passed 39/39 package tests, including successful
default initialization, invalid manager input, and an unwritable project-root
negative case. This closes only the package-init matrix cell; registry and
remaining manager operation error classification, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open. Because this is
a C++ package-tool API with no VJ stdlib exposure, VM/native VJ fixture
evidence is not applicable to this cell.

### Stage12.39 P3-01 package install Result boundary — 2026-08-31

The package installation contract is recorded in
[`vj-runtime-option-result-package-install-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-install-contract-2026-08-31.md).
`pm_install` now returns `VJPackageInstallResult` with explicit classifications
for invalid input, manifest/lockfile loading, frozen-lockfile validation,
lifecycle hooks, dependency installation, lockfile creation/graph collection,
lockfile saving, and postinstall failure. The CLI consumes the structured
result directly, and `pm_add` explicitly consumes only the success value as a
separate operation boundary.

`zig build test-vjpm` passed 56/56 CLI tests and `zig build test-package`
passed 39/39 package tests, covering successful installation, invalid manager
input, missing and malformed manifests, frozen-lockfile failure, registry
failure, lifecycle behavior, transitive dependencies, and lockfile graph
behavior. This closes only the package-install matrix cell; remaining registry
and manager operation classification, cancellation/fatal-error expansion, and
the aggregate P3-01 evidence gate remain open. Because this is a C++
package-tool API with no VJ stdlib exposure, VM/native VJ fixture evidence is
not applicable to this cell.

### Stage12.40 P3-01 package add Result boundary — 2026-08-31

The package-add contract is recorded in
[`vj-runtime-option-result-package-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-add-contract-2026-08-31.md).
`pm_add` now returns `VJPackageAddResult` with explicit classifications for
invalid input, manifest loading, dependency-name and constraint
allocation/parsing, dependency-list allocation, manifest saving, and
installation failure. The dependency-list owner reports allocation failure
without dereferencing a null array, and the CLI consumes the structured result
directly.

`zig build test-vjpm` passed 57/57 CLI tests and `zig build test-package`
passed 39/39 package tests, covering runtime/dev dependency insertion,
invalid-argument handling, and package dependency/lockfile behavior. This
closes only the package-add matrix cell; remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. Because this is a C++ package-tool
API with no VJ stdlib exposure, VM/native VJ fixture evidence is not applicable
to this cell.

### Stage12.41 P3-01 package remove Result boundary — 2026-08-31

The package-remove contract is recorded in
[`vj-runtime-option-result-package-remove-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-remove-contract-2026-08-31.md).
`pm_remove` now returns `VJPackageRemoveResult` with explicit classifications
for invalid input, manifest loading, missing dependencies, and manifest saving
failure. The CLI consumes the structured result directly, and success requires
the dependency to be found, removed, and persisted.

`zig build test-vjpm` passed 58/58 CLI tests, covering successful removal,
runtime/development dependency behavior, invalid manager input, and a missing
dependency negative case. This closes only the package-remove matrix cell;
remaining registry and manager operation classification, cancellation/fatal-
error expansion, and the aggregate P3-01 evidence gate remain open. Because
this is a C++ package-tool API with no VJ stdlib exposure, VM/native VJ fixture
evidence is not applicable to this cell.

### Stage12.42 P3-01 package update Result boundary — 2026-08-31

The package-update contract is recorded in
[`vj-runtime-option-result-package-update-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-update-contract-2026-08-31.md).
`pm_update` now returns `VJPackageUpdateResult` with explicit classifications
for invalid input, manifest loading, missing named packages, dependency update
failure, and lockfile create/graph/save failures. Update-all fails closed when
any requested dependency cannot be updated instead of silently returning
success, and the CLI consumes the structured result directly.

`zig build test-vjpm` passed 59/59 CLI tests, covering specific/all update
behavior and invalid manager/missing package negative cases. This closes only
the package-update matrix cell; remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package-tool API with no VJ
stdlib exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.43 P3-01 package publish Result boundary — 2026-08-31

The package-publish contract is recorded in
[`vj-runtime-option-result-package-publish-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-publish-contract-2026-08-31.md).
`pm_publish` now returns `VJPackagePublishResult` with explicit classifications
for invalid input, manifest loading, an unconfigured registry, and publish
failure. The CLI consumes the structured result directly. The focused
file-backed registry remains the only shipped publish lane; the public registry
endpoint is still unassigned and is not claimed closed by this task.

`zig build test-vjpm` passed 60/60 CLI tests, including file-registry publish
and install round-trip, invalid manager input, and unconfigured-registry
negative coverage. This closes only the package-publish matrix cell; remaining
public-registry assignment, manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package-tool API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.44 P3-01 registry publish Result boundary — 2026-08-31

The low-level registry-publish contract is recorded in
[`vj-runtime-option-result-registry-publish-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-publish-contract-2026-08-31.md).
`registry_publish_package` now returns `VJRegistryPublishResult` with explicit
classifications for invalid arguments, unsupported registries, registry and
package directory failures, existing-package removal, source copying,
manifest saving, and missing main files. `pm_publish` propagates the exact
diagnostic through its structured result. The focused file-backed registry is
the only shipped publish lane; the public registry endpoint remains
unassigned.

`zig build test-vjpm` passed 61/61 CLI tests, including file-registry publish
and install round-trip and invalid-argument coverage. This closes only the
low-level registry-publish matrix cell; remaining public-registry assignment,
manager operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. Because this is a C++ package-tool
API with no VJ stdlib exposure, VM/native VJ fixture evidence is not applicable
to this cell.

### Stage12.45 P3-01 package script run Result boundary — 2026-08-31

The package-script-run contract is recorded in
[`vj-runtime-option-result-package-run-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-run-contract-2026-08-31.md).
`pm_run` now returns `VJPackageRunResult` with explicit classifications for
invalid input, manifest loading, absent scripts, missing script names, and
execution failure, while preserving the script process exit code. The CLI
returns the script's non-zero exit code and uses status 1 for setup failures.

`zig build test-vjpm` passed 62/62 CLI tests, including named-script execution,
invalid manager input, and missing-script negative coverage. This closes only
the package-script-run matrix cell; remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package-tool API with no VJ
stdlib exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.46 P3-01 outdated-package Result boundary — 2026-08-31

The outdated-package contract is recorded in
[`vj-runtime-option-result-package-outdated-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-outdated-contract-2026-08-31.md).
`pm_outdated` now returns `VJPackageOutdatedResult` with `outdated_count` and
explicit invalid-input and manifest-load errors. Empty dependency sets remain
successful checks, while missing installed packages and unavailable latest
metadata remain reportable `unknown` states. The CLI consumes the structured
result and exits non-zero for setup failures.

`zig build test-vjpm` passed 63/63 CLI tests, including empty-dependency,
invalid-manager, and missing-manifest coverage. This closes only the
outdated-package matrix cell; remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package-tool API with no VJ
stdlib exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.47 P3-01 package audit Result boundary — 2026-08-31

The package-audit contract is recorded in
[`vj-runtime-option-result-package-audit-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-audit-contract-2026-08-31.md).
`pm_audit` now returns `VJPackageAuditResult` with vulnerability and scanned
package counts plus explicit invalid-input and manifest-load errors. The CLI
consumes the structured result and exits non-zero for setup failures; zero
findings remain a successful audit result.

`zig build test-vjpm` passed 64/64 CLI tests, including clean audit output,
invalid manager input, and missing-manifest negative coverage. This closes only
the package-audit matrix cell; remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package-tool API with no VJ
stdlib exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.48 P3-01 package cache clean Result boundary — 2026-08-31

The package-cache-clean contract is recorded in
[`vj-runtime-option-result-package-cache-clean-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-cache-clean-contract-2026-08-31.md).
`pm_cache_clean` now returns `VJPackageCacheCleanResult` with removed-entry
count plus explicit invalid-input, cache-scan, removal, and recreation
failures. Absent and empty caches remain successful no-op results. The CLI
consumes the structured result and exits non-zero for cleanup failures instead
of printing success after a failed operation.

`zig build test-vjpm` passed 65/65 CLI tests, including missing-cache no-op,
one-entry cleanup with returned count, invalid cache-path negative coverage,
and the existing CLI cleanup path. This closes only the package-cache-clean
matrix cell; remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package-tool API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.49 P3-01 package list Result boundary — 2026-08-31

The package-list contract is recorded in
[`vj-runtime-option-result-package-list-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-list-contract-2026-08-31.md).
`pm_list` now returns `VJPackageListResult` with installed-package count plus
explicit invalid-input, project-manifest, package-scan, and installed-manifest
load failures. Empty package directories remain successful results. The CLI
consumes the structured result and exits non-zero for listing failures instead
of reporting a failed scan as an empty list.

`zig build test-vjpm` passed 66/66 CLI tests, including invalid manager input,
missing project manifest, empty package directory, one installed package, and
the existing CLI list and `ls` alias paths. This closes only the package-list
matrix cell; remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package-tool API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.50 P3-01 registry package install Result boundary — 2026-08-31

The internal registry-install contract is recorded in
[`vj-runtime-option-result-registry-install-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-install-contract-2026-08-31.md).
`registry_install_package` now returns `VJRegistryInstallResult`: successful
reuse or installation carries the resolved version in the result, while
invalid input and unavailable staged/cache/file-registry packages are explicit
failures. All install, transitive-install, and update callers consume the
structured result; no nullable version output parameter remains.

`zig build test-vjpm` passed 66/66 CLI tests, including staged/file-registry
installation and update success paths, missing-registry failure, transitive
installation, and package-manager failure propagation. This closes only the
internal registry-install matrix cell. Remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. Because this is a C++ package-tool
API with no VJ stdlib exposure, VM/native VJ fixture evidence is not applicable
to this cell.

### Stage12.51 P3-01 registry metadata Result boundary — 2026-08-31

The internal metadata-fetch contract is recorded in
[`vj-runtime-option-result-registry-metadata-contract-2026-08-31.md`](../../design/vj-runtime-option-result-registry-metadata-contract-2026-08-31.md).
`registry_fetch_metadata` now returns `VJRegistryMetadataResult` for installed,
cache, and file-registry lookup paths. It explicitly classifies invalid input,
missing metadata, and an unreadable existing manifest; cache and registry
matches now honor the optional version constraint just like installed matches.
`pm_outdated` consumes the result value, preserving unavailable latest metadata
as an unknown report rather than a fabricated version or execution failure.

`zig build test-vjpm` passed 66/66 CLI tests, including empty-dependency
outdated success, staged/file-registry installation and update paths, and
missing-source failure propagation. This closes only the internal
registry-metadata matrix cell. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package-tool API with no VJ
stdlib exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.52 P3-01 package manager create Result boundary — 2026-08-31

The package-manager-create contract is recorded in
[`vj-runtime-option-result-package-manager-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-manager-create-contract-2026-08-31.md).
`pm_create` now returns `VJPackageManagerCreateResult`, classifying invalid
arena input, manager allocation, registry configuration, and installed-cache
allocation failures. All callers consume the result value explicitly; no
nullable manager pointer is used as an unclassified failure sentinel.

`zig build test-vjpm` passed 67/67 CLI tests and `zig build test-package`
passed 39/39 package tests, including configured/default creation, invalid
arena negative coverage, staged/file-registry installation, and failure
propagation. This closes only the package-manager-create matrix cell.
Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package-tool API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.53 P3-01 package dependency lookup Result boundary — 2026-08-31

The dependency-lookup contract is recorded in
[`vj-runtime-option-result-package-dependency-lookup-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-dependency-lookup-contract-2026-08-31.md).
`package_get_dependency` now returns `VJPackageDependencyLookupResult` with
the matched runtime or development dependency in `value`, explicit
`INVALID_ARGUMENT` and `NOT_FOUND` states, and a null success message. The
caller test no longer interprets a bare nullable pointer as both absence and
failure.

`zig build test-package` passed 39/39 tests, including runtime dependency
lookup, missing dependency, and invalid-package negative coverage. This closes
only the package-dependency lookup matrix cell. Remaining registry and manager
operation classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open. Because this is a C++ package API
with no VJ stdlib exposure, VM/native VJ fixture evidence is not applicable to
this cell.

### Stage12.54 P3-01 package dependency add Result boundary — 2026-08-31

The dependency-add contract is recorded in
[`vj-runtime-option-result-package-dependency-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-dependency-add-contract-2026-08-31.md).
`package_add_dependency` now returns `VJPackageDependencyAddResult` with
explicit invalid-input and allocation-failure states. The manifest parser and
`pm_add` consume the structured value, preserving failure propagation without
using a boolean sentinel.

`zig build test-package` passed 39/39 tests and `zig build test-vjpm` passed
67/67 CLI tests, including dependency-add success, invalid-input rejection, and
package-add failure propagation. This closes only the package-dependency add
matrix cell. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.55 P3-01 package create Result boundary — 2026-08-31

The package-create contract is recorded in
[`vj-runtime-option-result-package-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-package-create-contract-2026-08-31.md).
`package_create` now returns `VJPackageCreateResult` and explicitly classifies
invalid arena/name/length input plus package-object, name, and scripts-table
allocation failures. The manifest parser and `pm_init` consume the structured
result, preserving failure propagation without a nullable sentinel.

`zig build test-package` passed 40/40 tests and `zig build test-vjpm` passed
67/67 CLI tests, including construction success, invalid-input rejection,
manifest initialization, and manager propagation. This closes only the
package-create matrix cell. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package API with no VJ stdlib
exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.56 P3-01 lockfile create Result boundary — 2026-08-31

The lockfile-create contract is recorded in
[`vj-runtime-option-result-lockfile-create-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-create-contract-2026-08-31.md).
`lockfile_create` now returns `VJLockfileCreateResult`, distinguishing invalid
arena input from lockfile allocation failure. `lockfile_load`, install, and
update consume the structured result, preserving failure propagation without a
nullable sentinel.

`zig build test-package` passed 41/41 tests and `zig build test-vjpm` passed
67/67 CLI tests, including lockfile construction, invalid-input rejection, and
install/update lockfile generation. This closes only the lockfile-create matrix
cell. Remaining lockfile entry mutation, registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package API with no VJ stdlib
exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.57 P3-01 lockfile entry add Result boundary — 2026-08-31

The lockfile-entry-add contract is recorded in
[`vj-runtime-option-result-lockfile-entry-add-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-entry-add-contract-2026-08-31.md).
`lockfile_add_entry` now returns `VJLockfileEntryAddResult`, distinguishing
invalid lockfile/entry/arena input from entry-list allocation failure.
Lockfile loading and installed-package lockfile collection consume the result
and stop on append failure instead of continuing through a null allocation.

`zig build test-package` passed 43/43 tests and `zig build test-vjpm` passed
67/67 CLI tests, including entry append, invalid-input rejection, and
install/update lockfile generation. This closes only the lockfile-entry-add
matrix cell. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.58 P3-01 lockfile entry lookup Result boundary — 2026-08-31

The lockfile-entry lookup contract is recorded in
[`vj-runtime-option-result-lockfile-entry-lookup-contract-2026-08-31.md`](../../design/vj-runtime-option-result-lockfile-entry-lookup-contract-2026-08-31.md).
`lockfile_get_entry` now returns `VJLockfileEntryLookupResult`, distinguishing
invalid lockfile/name/length input from a valid lookup miss. Collection, frozen
validation, install, and update consume the structured result, preserving
missing-entry behavior without using a raw pointer as the status contract.

`zig build test-package` passed 43/43 tests and `zig build test-vjpm` passed
67/67 CLI tests, including hit/miss and invalid-input lookup coverage plus
frozen/install/update lockfile paths. This closes only the lockfile-entry
lookup matrix cell. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.59 P3-01 version parse Result boundary — 2026-08-31

The version-parse contract is recorded in
[`vj-runtime-option-result-version-parse-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-parse-contract-2026-08-31.md).
`version_parse` now returns `VJVersionParseResult`, distinguishing invalid
arguments from invalid format and constructing the parsed value transactionally
without a nullable output pointer or partial writes. Version-constraint,
manifest, and lockfile parsing consume the structured result.

`zig build test-package` passed 44/44 tests and `zig build test-vjpm` passed
67/67 CLI tests, including supported version forms, invalid-input coverage,
and manifest/lockfile/install/update callers. This closes only the version-parse
matrix cell. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.60 P3-01 version constraint parse Result boundary — 2026-08-31

The version-constraint contract is recorded in
[`vj-runtime-option-result-version-constraint-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-constraint-contract-2026-08-31.md).
`version_constraint_parse` now returns `VJVersionConstraintParseResult`,
distinguishing invalid arguments, invalid constraint syntax, and arena
allocation failure. Recursive AND-chain parsing propagates child failures
instead of returning a partially linked constraint. Manifest dependency
parsing and `pm_add` consume the structured result.

`zig build test-package` passed 45/45 tests and `zig build test-vjpm` passed
67/67 CLI tests, including exact/operator/star/compound success,
invalid-input coverage, and manifest/package-add callers. This closes only the
version-constraint matrix cell. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package API with no VJ stdlib
exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.61 P3-01 version to string Result boundary — 2026-08-31

The version-formatting contract is recorded in
[`vj-runtime-option-result-version-to-string-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-to-string-contract-2026-08-31.md).
`version_to_string` now returns `VJVersionToStringResult`, distinguishing
invalid arguments, fixed-buffer format overflow, and arena allocation failure.
It checks the required `snprintf` length before copying, and constraint
serialization consumes the structured result instead of passing a null version
string onward.

`zig build test-package` passed 46/46 tests and `zig build test-vjpm` passed
67/67 CLI tests, including simple/prerelease success, invalid-input coverage,
and constraint serialization callers. This closes only the version-formatting
matrix cell. Remaining registry and manager operation classification,
cancellation/fatal-error expansion, and the aggregate P3-01 evidence gate
remain open. Because this is a C++ package API with no VJ stdlib exposure,
VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.62 P3-01 version constraint to string Result boundary — 2026-08-31

The constraint-formatting contract is recorded in
[`vj-runtime-option-result-version-constraint-to-string-contract-2026-08-31.md`](../../design/vj-runtime-option-result-version-constraint-to-string-contract-2026-08-31.md).
`version_constraint_to_string` now returns
`VJVersionConstraintToStringResult`, distinguishing invalid arguments, unknown
or oversized formatting, and arena allocation failure. Recursive formatting
propagates child results and checks bounded `snprintf` lengths. Manifest saving
consumes the result and returns `CONSTRAINT_FORMAT_FAILED` instead of replacing
a failed dependency constraint with `"*"`.

`zig build test-package` passed 47/47 tests and `zig build test-vjpm` passed
67/67 CLI tests, including constraint formatting, invalid-input coverage,
unknown operators, and manifest/package-add callers. This closes only the
constraint-formatting matrix cell. Remaining registry and manager operation
classification, cancellation/fatal-error expansion, and the aggregate P3-01
evidence gate remain open. Because this is a C++ package API with no VJ stdlib
exposure, VM/native VJ fixture evidence is not applicable to this cell.

### Stage12.63 P3-01 propagation — 2026-08-31

The propagation contract is recorded in
[`vj-runtime-option-result-propagation-contract-2026-08-31.md`](../../design/vj-runtime-option-result-propagation-contract-2026-08-31.md).
Typed `match` propagation preserves the concrete `Result<T,E>` return boundary
for both success and error arms; each arm is checked independently and invalid
payloads fail before executable output. The refreshed VM passed the positive
fixture through both `Ok` and `Err` paths, while the invalid propagation
fixture failed semantic analysis. The filtered native pipeline passed the
propagation positive and negative rows. This closes the P3-01 propagation
matrix cell; serialization, FFI, async, ignored-result policy, boundary
migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate
remain open.

### Stage12.64 P3-01 network HTTP POST Result boundary — 2026-08-31

The network POST contract is recorded in
[`vj-runtime-option-result-network-http-post-contract-2026-08-31.md`](../../design/vj-runtime-option-result-network-http-post-contract-2026-08-31.md).
`std.net.httpPostResult` returns `Result<string, object>` for the response body
and preserves structured `net/httpPost` errors across invalid arguments,
transport failure, and response allocation failure. A real local HTTP server
fixture passed the POST body/status path, and a no-server fixture passed the
transport-error path, through both the VM and separately built native
executables. The observed macOS libhv `std::locale` invalid-free while
constructing POST headers was fixed at the shared arithmetic conversion root
by using locale-free numeric formatting; no POST-only bypass was introduced.
This closes only the network POST Result boundary cell; serialization, FFI,
async, ignored-result policy, broader boundary migration,
cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.65 P3-01 network HTTP request Result boundary - 2026-08-31

- [x] VM/native checked generic HTTP request boundary preserves exact response body as `Result::Ok(body)` and maps invalid arguments/transport failure to structured `Result::Err` with canonical network error fields.
- Evidence: `docs/design/vj-runtime-option-result-network-http-request-contract-2026-08-31.md`, `tests/misc/testNetHttpRequestResult.vj`, `tests/misc/testNetHttpRequestResultInvalid.vj`, and `scripts/checks/runtime/check_vj_net_http_request_result_vm_native.sh`; the focused script passed real local non-GET request and no-server transport-error paths in both VM and native lanes.
- Root cause: valid zero-length header/body slices are allocated as empty C strings on the native checked path, so they are not misclassified as allocation failures before backend dispatch.
- Scope: this closes only the network HTTP request Result boundary slice. Cancellation/fatal-error expansion and the aggregate P3-01 gate remain open.

### Stage12.136 P3-04 synchronous listener blocking-effect admission - 2026-09-01

Trusted Express direct/native route registration now rejects a registered local
handler or inline lambda that resolves to a callable carrying the explicit
`BLOCKING` effect. The semantic check is bound to the canonical
`express/appRoutes.vj` and `express/mod.vj` owners and reuses the existing
`Symbol::function_effects` carrier; unknown effects are not inferred or
rewritten.

Evidence: `tests/express/blockingListenerRoutePositive.vj` and
`tests/express/blockingListenerRouteInvalid.vj`, via
`scripts/checks/runtime/check_vj_runtime_http_blocking_listener_vm_native.sh`.
The positive passed in VM and a separately built native executable. The
negative produced the same blocking-listener diagnostic in VM and native
compiler lanes. This closes only the known-effect listener admission slice;
unknown/transitive effects, remaining owner contracts, and aggregate P3-04
evidence remain open.

### Stage12.137 P3-04 trusted public std.time blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING` metadata to canonical public `std.time.sleep`; keep other time exports and project-local lookalikes `UNKNOWN`.
- Evidence: the private and public time contracts, W15 symbol/IR assertions, VM/native positive fixture, and VM/native async blocking negative all passed. See `docs/design/vj-runtime-function-effect-metadata-contract-2026-09-01.md` and `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh`.
- Root cause: `_time_sleep` and `std.time.sleep` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit `BLOCKING` mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.137; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.138 P3-04 trusted public std.net.httpGet blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.net.httpGet`; keep Result-based and other network exports `UNKNOWN`.
- Evidence: the private and public net contracts, W15 symbol/IR assertions, and a real local HTTP positive fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_net_http_get_effect_vm_native.sh`.
- Root cause: `_net_http_get` and `std.net.httpGet` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.138; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.139 P3-04 trusted public std.fs.exists blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.exists`; keep other filesystem exports and project-local lookalikes `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions, and a real repository-filesystem positive fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_exists_effect_vm_native.sh`.
- Root cause: `_fs_exists` and `std.fs.exists` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.139; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.140 P3-04 trusted public std.fs.existsResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.existsResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions, and a real repository-filesystem `Result::Ok` fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_exists_result_effect_vm_native.sh`.
- Root cause: `_fs_exists_checked` and `std.fs.existsResult` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.140; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.141 P3-04 trusted public std.fs.read blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.read`; keep checked read, mutation, and other filesystem exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions, and a real repository-file read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_effect_vm_native.sh`.
- Root cause: `_fs_read_file` and `std.fs.read` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.141; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.142 P3-04 trusted public std.fs.write mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.write`; keep checked write, append, and other filesystem exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_write_effect_vm_native.sh`.
- Root cause: `_fs_write_file` and `std.fs.write` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.142; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.143 P3-04 trusted public std.fs.append mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.append`; keep checked append, write Result, and other filesystem exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/append/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_append_effect_vm_native.sh`.
- Root cause: `_fs_append_file` and `std.fs.append` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.143; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.144 P3-04 trusted public std.fs.appendResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.appendResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file `Result::Ok(true)`/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_append_result_effect_vm_native.sh`.
- Root cause: `_fs_append_file_checked` and `std.fs.appendResult` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.144; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.145 P3-04 trusted public std.fs.open resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.open`; keep `openResult`, `openDir`, and other filesystem exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all four effect dimensions, and a real temporary-file handle acquisition/close fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_open_effect_vm_native.sh`.
- Root cause: `_fs_open` and `std.fs.open` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.145; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.146 P3-04 trusted public std.fs.openResult resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openResult`; keep `openDir`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all four effect dimensions, and a real temporary-file handle acquisition/close fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_open_result_effect_vm_native.sh`.
- Root cause: `_fs_open_checked` and `std.fs.openResult` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.146; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.147 P3-04 trusted public std.fs.openDir resource/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openDir`; keep `openDirResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-directory handle acquisition/close fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_open_dir_effect_vm_native.sh`.
- Root cause: `_fs_open_dir` and `std.fs.openDir` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.147; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.148 P3-04 trusted public std.fs.openDirResult resource/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.openDirResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-directory handle acquisition/close fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_open_dir_result_effect_vm_native.sh`.
- Root cause: `_fs_open_dir_checked` and `std.fs.openDirResult` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.148; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.149 P3-04 trusted public std.fs.close resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.close`; keep `closeResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all four effect dimensions, and a real temporary-file handle open/close/closed-state fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_close_effect_vm_native.sh`.
- Root cause: `_fs_close_handle` and `std.fs.close` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.149; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.150 P3-04 trusted public std.fs.closeResult resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.closeResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all four effect dimensions, and a real temporary-file handle `Result::Ok(true)`/closed-state fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_close_result_effect_vm_native.sh`.
- Root cause: `_fs_close_handle_checked` and `std.fs.closeResult` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit resource/mutation/blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.150; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.151 P3-04 trusted public std.fs.readChunk blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChunk`; keep `readChunkResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/flush/reopen/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_chunk_effect_vm_native.sh`.
- Root cause: `_fs_read_chunk` and `std.fs.readChunk` lacked an owner-level effect contract. Registration and trusted canonical import propagation now carry one explicit blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.151; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.152 P3-04 trusted public std.fs.readChunkResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChunkResult`; keep `writeChunk`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/flush/reopen/read Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_chunk_result_effect_vm_native.sh`.
- Root cause: `_fs_read_chunk_checked` and `std.fs.readChunkResult` were absent from the owning runtime/export path, so checked host reads had no canonical effect contract. The runtime, ABI, builtin registration, and trusted canonical import propagation now carry one explicit blocking/native mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.152; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.153 P3-04 trusted public std.fs.writeChunk mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChunk`; keep `writeChunkResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/flush/close/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_write_chunk_effect_vm_native.sh`.
- Root cause: `_fs_write_chunk` and `std.fs.writeChunk` lacked an owner-level mutation/blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.153; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.154 P3-04 trusted public std.fs.writeChunkResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChunkResult`; keep `flush`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/flush/close/readback Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_write_chunk_result_effect_vm_native.sh`.
- Root cause: `_fs_write_chunk_checked` and `std.fs.writeChunkResult` lacked an owner-level mutation/blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.154; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.155 P3-04 trusted public std.fs.flush mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.flush`; keep `flushResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/flush/close/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_flush_effect_vm_native.sh`.
- Root cause: `_fs_flush_handle` and `std.fs.flush` lacked an owner-level mutation/blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.155; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.156 P3-04 trusted public std.fs.flushResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.flushResult`; keep `seek`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/flush/close/readback Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_flush_result_effect_vm_native.sh`.
- Root cause: `_fs_flush_handle_checked` and `std.fs.flushResult` lacked an owner-level mutation/blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.156; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.157 P3-04 trusted public std.fs.seek mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.seek`; keep `seekResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/seek/readback fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_seek_effect_vm_native.sh`.
- Root cause: `_fs_seek` and `std.fs.seek` lacked an owner-level mutation/blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.157; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.158 P3-04 trusted public std.fs.seekResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.seekResult`; keep `tell`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file write/seek/readback Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_seek_result_effect_vm_native.sh`.
- Root cause: `std.fs.seekResult` lacked an owner-level mutation/blocking/native effect contract. The existing checked builtin registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.158; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.159 P3-04 trusted public std.fs.tell blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tell`; keep `tellResult`, `eof`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/seek/offset-observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_tell_effect_vm_native.sh`.
- Root cause: `_fs_tell` and `std.fs.tell` lacked an owner-level blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.159; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.160 P3-04 trusted public std.fs.tellResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tellResult`; keep `eof`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/seek/offset-observation Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_tell_result_effect_vm_native.sh`.
- Root cause: `std.fs.tellResult` lacked an owner-level blocking/native effect contract. The existing checked builtin registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.160; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.161 P3-04 trusted public std.fs.eof blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.eof`; keep `eofResult`, other filesystem Result, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/seek/read-to-EOF/observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_eof_effect_vm_native.sh`.
- Root cause: `_fs_eof` and `std.fs.eof` lacked an owner-level blocking/native effect contract. Registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.161; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.162 P3-04 trusted public std.fs.eofResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.eofResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/seek/EOF-observation Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_eof_result_effect_vm_native.sh`.
- Root cause: `std.fs.eofResult` lacked an owner-level blocking/native effect contract. The existing checked builtin registration and trusted canonical import propagation now carry one explicit mask into semantic and IR consumers without name inference or compatibility paths.
- Scope: closes only Stage12.162; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.163 P3-04 trusted public std.fs.isOpenResult blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isOpenResult`; keep `isFileHandleResult`, other handle-kind, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file live/closed-state observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_open_result_effect_vm_native.sh`.
- Root cause: `_fs_is_open_checked` and `std.fs.isOpenResult` lacked an owner-level registry-observation contract. Registration and trusted canonical import propagation now carry one explicit blocking/native mask into semantic and IR consumers without mutation inference or compatibility paths.
- Scope: closes only Stage12.163; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.164 P3-04 trusted public std.fs.isFileHandleResult blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isFileHandleResult`; keep `isDirHandleResult`, other handle-kind, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file file-handle observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_file_handle_result_effect_vm_native.sh`.
- Root cause: `_fs_is_file_handle_checked` and `std.fs.isFileHandleResult` lacked an owner-level registry-observation contract. Registration and trusted canonical import propagation now carry one explicit blocking/native mask into semantic and IR consumers without mutation inference or compatibility paths.
- Scope: closes only Stage12.164; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.165 P3-04 trusted public std.fs.isDirHandleResult blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isDirHandleResult`; keep legacy `isOpen`, other handle-kind, and legacy exports `UNKNOWN`.
- Evidence: the checked private and public filesystem contracts, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory directory-handle observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_dir_handle_result_effect_vm_native.sh`.
- Root cause: `_fs_is_dir_handle_checked` and `std.fs.isDirHandleResult` lacked an owner-level registry-observation contract. Registration and trusted canonical import propagation now carry one explicit blocking/native mask into semantic and IR consumers without mutation inference or compatibility paths.
- Scope: closes only Stage12.165; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.166 P3-04 trusted public std.fs.isOpen blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isOpen`; keep `isFileHandle`, other handle-kind, and legacy exports `UNKNOWN`.
- Evidence: the existing private `_fs_is_open` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file live/closed-state fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_open_effect_vm_native.sh`.
- Root cause: `_fs_is_open` already had a private owner row, but `std.fs.isOpen` lacked canonical trusted-export propagation. The owner row now reaches semantic and IR consumers directly without mutation inference or compatibility paths.
- Scope: closes only Stage12.166; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.167 P3-04 trusted public std.fs.isFileHandle blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isFileHandle`; keep `isDirHandle`, other handle-kind, and legacy exports `UNKNOWN`.
- Evidence: the existing private `_fs_is_file_handle` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file live/closed file-handle-kind fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_file_handle_effect_vm_native.sh`.
- Root cause: `_fs_is_file_handle` already had a private owner row, but `std.fs.isFileHandle` lacked canonical trusted-export propagation. The owner row now reaches semantic and IR consumers directly without mutation inference or compatibility paths.
- Scope: closes only Stage12.167; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.168 P3-04 trusted public std.fs.isDirHandle blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.isDirHandle`; keep other handle-kind and legacy exports `UNKNOWN`.
- Evidence: the existing private `_fs_is_dir_handle` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory live/closed directory-handle-kind fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_is_dir_handle_effect_vm_native.sh`.
- Root cause: `_fs_is_dir_handle` already had a private owner row, but `std.fs.isDirHandle` lacked canonical trusted-export propagation. The owner row now reaches semantic and IR consumers directly without mutation inference or compatibility paths.
- Scope: closes only Stage12.168; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.169 P3-04 trusted public std.fs.readDirNext blocking/native-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readDirNext`; keep other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_read_dir_next` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory entry observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_dir_next_effect_vm_native.sh`.
- Root cause: `_fs_read_dir_next` and `std.fs.readDirNext` lacked an owner-level effect contract, so mutex-serialized native directory-stream observation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation inference or compatibility paths.
- Scope: closes only Stage12.169; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.170 P3-04 trusted public std.fs.delete mutating/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.delete`; keep other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_remove` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file create/remove fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_delete_effect_vm_native.sh`.
- Root cause: `_fs_remove` and `std.fs.delete` lacked an owner-level effect contract, so the host filesystem mutation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without resource-consumption inference or compatibility paths.
- Scope: closes only Stage12.170; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.171 P3-04 trusted public std.fs.listDir blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDir`; keep other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_read_dir` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory two-entry listing fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_list_dir_effect_vm_native.sh`.
- Root cause: `_fs_read_dir` and `std.fs.listDir` lacked an owner-level effect contract, so host directory listing stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation inference or compatibility paths.
- Scope: closes only Stage12.171; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.172 P3-04 trusted public std.fs.mkdir mutating/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdir`; keep other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_mkdir` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-parent child-directory creation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_mkdir_effect_vm_native.sh`.
- Root cause: `_fs_mkdir` and `std.fs.mkdir` lacked an owner-level effect contract, so the host directory mutation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without resource-consumption inference or compatibility paths.
- Scope: closes only Stage12.172; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.173 P3-04 trusted public std.fs.mkdirAll mutating/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAll`; keep other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_mkdir_all` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-parent nested-directory creation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_mkdir_all_effect_vm_native.sh`.
- Root cause: `_fs_mkdir_all` and `std.fs.mkdirAll` lacked an owner-level effect contract, so the host recursive directory mutation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without resource-consumption inference or compatibility paths.
- Scope: closes only Stage12.173; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.174 P3-04 trusted public std.fs.permissions blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissions`; keep `setPermissions`, checked/Result permission exports, and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_permissions` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file permission observation fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_permissions_effect_vm_native.sh`.
- Root cause: `_fs_permissions` and `std.fs.permissions` lacked an owner-level effect contract, so host permission observation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation or resource-consumption inference or compatibility paths.
- Scope: closes only Stage12.174; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.175 P3-04 trusted public std.fs.setPermissions mutating/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissions`; keep checked/Result permission exports and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_set_permissions` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file permission mutation/re-read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_set_permissions_effect_vm_native.sh`.
- Root cause: `_fs_set_permissions` and `std.fs.setPermissions` lacked an owner-level effect contract, so host permission mutation stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without resource-consumption inference or compatibility paths.
- Scope: closes only Stage12.175; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.176 P3-04 trusted public std.fs.tempFile resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFile`; keep `tempDir`, `tempPath`, checked/Result temporary-resource exports, and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_temp_file` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all four effect dimensions, and a real caller-owned temporary-file create/observe/remove fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_file_effect_vm_native.sh`.
- Root cause: `_fs_temp_file` and `std.fs.tempFile` lacked an owner-level effect contract, so host temporary-file creation and resource consumption stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.176; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.177 P3-04 trusted public std.fs.tempDir resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDir`; keep `tempPath`, checked/Result temporary-resource exports, and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_temp_dir` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all four effect dimensions, and a real caller-owned temporary-directory create/observe/remove fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_dir_effect_vm_native.sh`.
- Root cause: `_fs_temp_dir` and `std.fs.tempDir` lacked an owner-level effect contract, so host temporary-directory creation and resource consumption stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.177; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.178 P3-04 trusted public std.fs.tempPath blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.tempPath`; keep mutation and resource-consumption clear, and keep checked/Result temporary-resource exports and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_temp_path` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions and clear mutation/resource bits, and a real host temporary-directory resolution fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_path_effect_vm_native.sh`.
- Root cause: `_fs_temp_path` and `std.fs.tempPath` lacked an owner-level effect contract, so host temporary-directory lookup stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation/resource inference or compatibility paths.
- Scope: closes only Stage12.178; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.179 P3-04 trusted public std.fs.readChecked blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readChecked`; keep mutation/resource consumption clear, `readResult`, and other filesystem and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_read_checked` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file write/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_checked_effect_vm_native.sh`.
- Root cause: `_fs_read_checked` and `std.fs.readChecked` lacked an owner-level effect contract, so checked host file I/O stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation/resource inference or compatibility paths.
- Scope: closes only Stage12.179; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.180 P3-04 trusted public std.fs.readResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.readResult`; keep mutation and resource consumption clear and other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the existing `_fs_read_checked` blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file Result write/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_read_result_effect_vm_native.sh`.
- Root cause: `std.fs.readResult` lacked an owner-level public effect contract, so checked host file I/O stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without mutation/resource inference or compatibility paths.
- Scope: closes only Stage12.180; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.181 P3-04 trusted public std.fs.writeChecked mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeChecked`; keep `writeResult`, append, and other filesystem exports `UNKNOWN`.
- Evidence: the private `_fs_write_checked` builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file checked write/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_write_checked_effect_vm_native.sh`.
- Root cause: `_fs_write_checked` and `std.fs.writeChecked` lacked an owner-level effect contract, so host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.181; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.182 P3-04 trusted public std.fs.writeResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.writeResult`; keep other filesystem Result and legacy exports `UNKNOWN`.
- Evidence: the existing `_fs_write_checked` mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file Result write/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_write_result_effect_vm_native.sh`.
- Root cause: `std.fs.writeResult` lacked an owner-level public effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.182; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.183 P3-04 trusted public std.fs.listDirChecked blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDirChecked`; keep mutation and resource consumption clear and other directory-listing Result and legacy exports `UNKNOWN`.
- Evidence: the private `_fs_list_dir_checked` blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory entry/list fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_list_dir_checked_effect_vm_native.sh`.
- Root cause: `_fs_list_dir_checked` and `std.fs.listDirChecked` lacked an owner-level public effect contract, so checked host directory I/O stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without mutation/resource inference or compatibility paths.
- Scope: closes only Stage12.183; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.184 P3-04 trusted public std.fs.listDirResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.listDirResult`; keep mutation and resource consumption clear and other directory-listing and legacy exports `UNKNOWN`.
- Evidence: the existing `_fs_list_dir_checked` blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-directory Result entry/list fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_list_dir_result_effect_vm_native.sh`.
- Root cause: `std.fs.listDirResult` lacked an owner-level public effect contract, so checked host directory I/O stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without mutation/resource inference or compatibility paths.
- Scope: closes only Stage12.184; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.185 P3-04 trusted public std.fs.mkdirAllChecked mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAllChecked`; keep Result and other directory-creation exports `UNKNOWN`.
- Evidence: the private `_fs_mkdir_all_checked` mutation/blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real nested-directory creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_mkdir_all_checked_effect_vm_native.sh`.
- Root cause: `_fs_mkdir_all_checked` and `std.fs.mkdirAllChecked` lacked an owner-level public effect contract, so checked host directory mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.185; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.186 P3-04 trusted public std.fs.mkdirAllResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.mkdirAllResult`; keep other directory-creation and filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_mkdir_all_checked` mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all three effect dimensions, and a real nested-directory Result creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_mkdir_all_result_effect_vm_native.sh`.
- Root cause: `std.fs.mkdirAllResult` lacked an owner-level public effect contract, so checked host directory mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.186; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.187 P3-04 trusted public std.fs.deleteChecked mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.deleteChecked`; keep `deleteResult` and other filesystem exports `UNKNOWN`.
- Evidence: the private `_fs_delete_checked` mutation/blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file creation/deletion fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_delete_checked_effect_vm_native.sh`.
- Root cause: `_fs_delete_checked` and `std.fs.deleteChecked` lacked an owner-level public effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.187; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.188 P3-04 trusted public std.fs.deleteResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.deleteResult`; keep other filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_delete_checked` mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file Result deletion fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_delete_result_effect_vm_native.sh`.
- Root cause: `std.fs.deleteResult` lacked an owner-level public effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.188; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.189 P3-04 trusted public std.fs.permissionsChecked blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissionsChecked`; keep `permissionsResult` and other filesystem exports `UNKNOWN`.
- Evidence: the private `_fs_permissions_checked` blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for both effect dimensions, unknown export, and lookalike-module negative, and a real temporary-file permission-read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_permissions_checked_effect_vm_native.sh`.
- Root cause: `_fs_permissions_checked` and `std.fs.permissionsChecked` lacked an owner-level effect contract, so checked host filesystem observation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.189; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.190 P3-04 trusted public std.fs.permissionsResult blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.permissionsResult`; keep other filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_permissions_checked` blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for both effect dimensions, and a real temporary-file permission-read Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_permissions_result_effect_vm_native.sh`.
- Root cause: `std.fs.permissionsResult` lacked an owner-level effect contract, so checked host filesystem observation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.190; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.191 P3-04 trusted public std.fs.setPermissionsChecked mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissionsChecked`; keep `setPermissionsResult` and other filesystem exports `UNKNOWN`.
- Evidence: the private `_fs_set_permissions_checked` mutation/blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all three effect dimensions, unknown export, and lookalike-module negative, and a real temporary-file permission mutation/read fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_set_permissions_checked_effect_vm_native.sh`.
- Root cause: `_fs_set_permissions_checked` and `std.fs.setPermissionsChecked` lacked an owner-level effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.191; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.192 P3-04 trusted public std.fs.setPermissionsResult mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.fs.setPermissionsResult`; keep other filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_set_permissions_checked` mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all three effect dimensions, and a real temporary-file permission mutation/read Result fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_set_permissions_result_effect_vm_native.sh`.
- Root cause: `std.fs.setPermissionsResult` lacked an owner-level public effect contract, so checked host filesystem mutation and its wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.192; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.193 P3-04 trusted public std.fs.tempFileChecked resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFileChecked`; keep `tempFileResult` and other filesystem exports `UNKNOWN`.
- Evidence: the private `_fs_temp_file_checked` resource/mutation/blocking/native builtin contract plus the canonical public filesystem contract, W15 symbol/IR assertions for all four effect dimensions, unknown export, and lookalike-module negative, and a real caller-owned temporary-file creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_file_checked_effect_vm_native.sh`.
- Root cause: `_fs_temp_file_checked` and `std.fs.tempFileChecked` lacked an owner-level effect contract, so external resource acquisition, host mutation, and the synchronous wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.193; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.194 P3-04 trusted public std.fs.tempFileResult resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempFileResult`; keep other filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_temp_file_checked` resource/mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all four effect dimensions, and a real caller-owned temporary-file Result creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_file_result_effect_vm_native.sh`.
- Root cause: `std.fs.tempFileResult` lacked an owner-level public effect contract, so external resource acquisition, host mutation, and the synchronous wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.194; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.195 P3-04 trusted public std.fs.tempDirChecked resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDirChecked`; keep other filesystem directory Result exports `UNKNOWN`.
- Evidence: the checked `_fs_temp_dir_checked` resource/mutation/blocking/native builtin contract plus the canonical public contract, W15 symbol/IR assertions for all four effect dimensions, unknown export, and lookalike-module negative, and a real caller-owned temporary-directory creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_dir_checked_effect_vm_native.sh`.
- Root cause: synchronous `_fs_temp_dir_checked` and `std.fs.tempDirChecked` lacked an owner-level effect contract, so external resource acquisition, host mutation, and the synchronous wait stayed `UNKNOWN` after the trusted import boundary. The owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.195; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.196 P3-04 trusted public std.fs.tempDirResult resource/mutation/blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` metadata to canonical public `std.fs.tempDirResult`; keep other filesystem Result exports `UNKNOWN`.
- Evidence: the existing `_fs_temp_dir_checked` resource/mutation/blocking/native builtin contract plus the canonical public Result contract, W15 symbol/IR assertions for all four effect dimensions, unknown export, and lookalike-module negative, and a real caller-owned temporary-directory Result creation/removal fixture passed in VM and separately built native lanes. The async public negative was rejected with the same blocking diagnostic in both VM and native compiler lanes by `scripts/checks/runtime/check_vj_std_fs_temp_dir_result_effect_vm_native.sh`.
- Root cause: `std.fs.tempDirResult` lacked an owner-level public effect contract, so external resource acquisition, host mutation, and the synchronous wait stayed `UNKNOWN` after the trusted import boundary. The existing owner row now reaches semantic and IR consumers directly without inference or compatibility paths.
- Scope: closes only Stage12.196; remaining public owners, unknown/transitive callable effects, concurrent-access evidence, and aggregate P3-04 acceptance remain open.

### Stage12.197 P3-05 task lifecycle enum state contract - 2026-09-01
- [x] `std.task.state` returns the closed public `TaskState` enum with
  `Pending=0`, `Running=1`, `Ready=2`, `Failed=3`, `Cancelled=4`, and
  `Invalid=5`; declaration order is the discriminant contract.
- Evidence: `docs/design/vj-runtime-task-state-enum-contract-2026-09-01.md`,
  positive/negative VJ fixtures, and
  `scripts/checks/runtime/check_vj_task_typed_state_vm_native.sh` passed
  installed-pack VM, native O2, and typed-string negative lanes. The W15
  semantic/IR test passed within `143 total, 280 passed, 3 known baseline
  failures`; full runtime passed `10152/10152`; fresh build passed `63/63`.
- Root cause: the old task-state string boundary and variant-dropping
  semantic-pack synthesis prevented a typed closed state from surviving the
  import and codegen paths. Version-4 enum declaration persistence, imported
  enum metadata, stable integer ABI, and VM/native enum equality now repair the
  owning paths directly; no workaround, compatibility shim, fallback, or alias
  was added.
- Scope: closes only the task-lifecycle slice of P3-05. Other lifecycle state
  domains, the general exhaustive-handling gate, and persisted old/new state
  compatibility remain open.

### Stage12.198 P3-05 HTTP response lifecycle enum state contract - 2026-09-01
- [x] `std.net.responseState` returns the closed public `HttpResponseState`
  enum with `Ready=0`, `Committing=1`, `Committed=2`, `Cancelled=3`,
  `Failed=4`, and `Invalid=5`; declaration order is the discriminant contract.
- Evidence: `docs/design/vj-runtime-http-response-state-enum-contract-2026-09-01.md`,
  positive/negative VJ fixtures, and
  `scripts/checks/runtime/check_vj_net_http_response_state_vm_native.sh` passed
  VM/native lifecycle and typed-string negative lanes. W15 passed the imported
  enum/return-type contract within `144 total, 282 passed, 3 known baseline
  failures`; full C++20 runtime passed `10065/10065`; fresh build passed
  `63/63` steps.
- Root cause: VM and native HTTP response owners kept a boolean-only sent flag,
  unlike the existing owner-local typed response sink. The shared
  `VjHttpResponseState` now owns the connection state, the private integer ABI
  exposes it to `std.net`, and failed validation/transport commits remain
  observable as `Failed`; no workaround, compatibility shim, fallback, or
  alias was added.
- Scope: closes only the HTTP-lifecycle slice of P3-05. Compiler states,
  startup restore states, workflow outcomes, exhaustive handling, and
  persisted state-version compatibility remain open.

### Stage12.199 P3-05 compiler worker state enum contract - 2026-09-01
- [x] `VjCompilerWorkerState` exposes `Idle=0`, `Running=1`, and `Invalid=2`
  for the incremental compiler worker pool; declaration order is the stable
  discriminant contract.
- Evidence: the real worker transition/unit test and C++20 enum assertions
  passed; `scripts/checks/runtime/check_vj_compiler_worker_state_vm_native.sh`
  passed VM/native positive and negative source lanes; focused worker passed
  `5/5`, semantic smoke `136/136`, and fresh build `63/63`.
- Root cause: worker lifecycle was implicit in queue/active counters and had no
  typed query. The owner API derives the state under the existing pool mutex;
  no workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only the compiler-worker state slice. Startup restore states,
  workflow outcomes, exhaustive handling, and persisted variant compatibility
  remain open.

### Stage12.200 P3-05 startup restore state enum contract - 2026-09-01
- [x] Startup serializer and restore results use the closed scoped
  `VjStartupStateStatus` enum with stable discriminants `OK=0`,
  `INVALID_ARGUMENT=1`, `UNSUPPORTED_VALUE=2`, `MALFORMED=3`,
  `OUT_OF_MEMORY=4`, and `GLOBAL_RESTORE_FAILED=5`.
- Evidence: `docs/design/vj-runtime-startup-restore-state-enum-contract-2026-09-01.md`,
  C++20 semantic assertions (`142/142`), prepared-image restore-order VM/native
  control, deterministic failure-injection VM/native control, relocatable-state
  positive/negative VM evidence, and a fresh successful `zig build`.
- Root cause: the startup codec exposed an unscoped status enum, allowing
  accidental integer/status mixing at the preparation and application-runner
  owners. The owning return path is now typed directly without a second flag,
  fallback, compatibility shim, or alias.
- Scope: closes only the startup-restore state row. Workflow outcomes,
  exhaustive handling, and persisted variant compatibility remain open.

### Stage12.201 P3-05 closed-enum exhaustive handling - 2026-09-01
- [x] Resolved finite enum matches require complete variant coverage; partial
  payload patterns are errors, while unresolved/open subjects retain warnings.
- Evidence: `docs/design/vj-runtime-closed-enum-exhaustiveness-contract-2026-09-01.md`,
  semantic analyzer `44/44`, and the VM/native checker with complete positive
  matches plus missing-`Phase::End` negative compilation in both lanes; fresh
  `zig build` succeeded.
- Root cause: the semantic owner computed deterministic missing variants but
  emitted only a warning for a known closed enum. It now emits a semantic
  error on that owner path without adding a second analysis or compatibility
  layer.
- Scope: closes only the closed-enum exhaustive-handling row. Workflow
  outcomes, persisted state variants, and the remaining P3-05 gate remain open.

### Stage12.202 P3-05 race snapshot version policy - 2026-09-01
- [x] Race snapshots use a typed, append-only version contract: v2 legacy root,
  v3 try scopes, v4 timeout scopes, v5 retry scope, v6 nested retry scopes, v7
  retry parallel scopes, and v8 current nested-retry extension. Unsupported
  wire values are rejected before allocation.
- Evidence: `docs/design/vj-runtime-race-snapshot-version-contract-2026-09-01.md`,
  focused C++ snapshot test passed current/v2 restore and v1/v9 rejection, the
  source VM compensation snapshot target exited 0, and the native compensation
  snapshot host exited 0 with `PASS`.
- Root cause: raw ABI integers and repeated magic comparisons were the implicit
  compatibility policy. `VjWorkflowRaceSnapshotVersion` and its owning typed
  gates now define the accepted set and section thresholds directly in the
  race serializer/decoder; no workaround, compatibility shim, fallback, or
  alias was added.
- Scope: only race snapshot versioning is closed. Workflow outcomes, other
  snapshot formats, and the remaining P3-05 evidence/parent gate stay open.

### Stage12.73 P3-01 filesystem close Result boundary - 2026-08-31
- [x] VM/native checked filesystem close boundary returns `Result::Ok(true)` for open and already-closed file/directory handles, and structured `Result::Err` for invalid handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-close-contract-2026-08-31.md`, `tests/misc/testFsCloseResult.vj`, `tests/misc/testFsCloseResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_close_result_vm_native.sh`; after the deadlock fix, the focused script passed real file/directory close, repeated-close idempotence, and invalid-handle `fs/close/invalidHandle` rows through source-backed VM and native lanes and exited normally.
- Root cause: the legacy close boundary collapsed non-handle failures into `false`; the checked owners keep idempotent close success and invalid-handle error classification distinct, while native error construction occurs after releasing the handle mutex.
- Scope: this closes only the filesystem close Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.74 P3-01 filesystem writeChunk Result boundary - 2026-08-31
- [x] VM/native checked filesystem writeChunk boundary returns `Result::Ok(bytesWritten)` including `Ok(0)` for empty content, and structured `Result::Err` for invalid or closed handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-write-chunk-contract-2026-08-31.md`, `tests/misc/testFsWriteChunkResult.vj`, `tests/misc/testFsWriteChunkResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_write_chunk_result_vm_native.sh`; the focused script passed real temporary-file payload/empty-write and invalid-handle `fs/writeChunk/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy writeChunk boundary collapsed write failures into `-1`; the checked owners now preserve handle and write-error classification before Result construction.
- Scope: this closes only the filesystem writeChunk Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.75 P3-01 filesystem flush Result boundary - 2026-08-31
- [x] VM/native checked filesystem flush boundary returns `Result::Ok(true)` for an open file and structured `Result::Err` for invalid or closed handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-flush-contract-2026-08-31.md`, `tests/misc/testFsFlushResult.vj`, `tests/misc/testFsFlushResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_flush_result_vm_native.sh`; the focused script passed real temporary-file write/flush/readback and invalid-handle `fs/flush/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy flush boundary collapsed invalid handles and `fflush` failures into `false`; the checked owners now preserve handle and flush-error classification before Result construction, with native errors raised after releasing the handle mutex.
- Scope: this closes only the filesystem flush Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.76 P3-01 filesystem seek Result boundary - 2026-08-31
- [x] VM/native checked filesystem seek boundary returns `Result::Ok(true)` for valid `set`, `cur`, or `end` positioning and structured `Result::Err` for invalid handles or origins.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-seek-contract-2026-08-31.md`, `tests/misc/testFsSeekResult.vj`, `tests/misc/testFsSeekResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_seek_result_vm_native.sh`; the focused script passed real temporary-file reposition/readback and `fs/seek/invalidHandle` plus `fs/seek/invalidArgument` rows through source-backed VM and native lanes.
- Root cause: the legacy seek boundary collapsed handle, origin, and positioning failures into `false`; the checked owners now preserve handle/origin classification before Result construction, with native errors raised after releasing the handle mutex.
- Scope: this closes only the filesystem seek Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.77 P3-01 filesystem tell Result boundary - 2026-08-31
- [x] VM/native checked filesystem tell boundary returns `Result::Ok(offset)` for valid open files and structured `Result::Err` for invalid or closed handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-tell-contract-2026-08-31.md`, `tests/misc/testFsTellResult.vj`, `tests/misc/testFsTellResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_tell_result_vm_native.sh`; the focused script passed real temporary-file offset and `fs/tell/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy tell boundary collapsed invalid handles and position failures into `-1`; the checked owners now preserve handle and position-error classification before Result construction, with native errors raised after releasing the handle mutex.
- Scope: this closes only the filesystem tell Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.78 P3-01 filesystem eof Result boundary - 2026-08-31
- [x] VM/native checked filesystem EOF boundary returns `Result::Ok(false)` before EOF, `Result::Ok(true)` after EOF, and structured `Result::Err` for invalid or closed handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-eof-contract-2026-08-31.md`, `tests/misc/testFsEofResult.vj`, `tests/misc/testFsEofResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_eof_result_vm_native.sh`; the focused script passed real temporary-file EOF transition and `fs/eof/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy EOF boundary collapsed invalid handles into `false`; the checked owners now preserve handle classification before Result construction, with native errors raised after releasing the handle mutex.
- Scope: this closes only the filesystem EOF Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.79 P3-01 filesystem isOpen Result boundary - 2026-08-31
- [x] VM/native checked filesystem handle-state boundary returns `Result::Ok(true)` for open file/directory handles, `Result::Ok(false)` after explicit close, and structured `Result::Err` for non-handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-is-open-contract-2026-08-31.md`, `tests/misc/testFsIsOpenResult.vj`, `tests/misc/testFsIsOpenResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_is_open_result_vm_native.sh`; the focused script passed real temporary-file and temporary-directory open/close state plus `fs/isOpen/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy handle predicate collapsed non-handle values and closed-state observation into one boolean; the checked owners now preserve the known closed state as `Ok(false)` and classify only absent handles as invalid.
- Scope: this closes only the filesystem isOpen Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.80 P3-01 filesystem isFileHandle Result boundary - 2026-08-31
- [x] VM/native checked filesystem handle-kind boundary returns `Result::Ok(true)` for file handles including closed file handles, `Result::Ok(false)` for directory handles, and structured `Result::Err` for non-handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-is-file-handle-contract-2026-08-31.md`, `tests/misc/testFsIsFileHandleResult.vj`, `tests/misc/testFsIsFileHandleResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_is_file_handle_result_vm_native.sh`; the focused script passed real temporary file/directory kind checks, closed-handle retention, and `fs/isFileHandle/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy type predicate collapsed a non-handle failure and a directory false result into one boolean; the checked owners now preserve handle kind after close and classify only absent handles as invalid.
- Scope: this closes only the filesystem isFileHandle Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.81 P3-01 filesystem isDirHandle Result boundary - 2026-08-31
- [x] VM/native checked filesystem handle-kind boundary returns `Result::Ok(true)` for directory handles including closed directory handles, `Result::Ok(false)` for file handles, and structured `Result::Err` for non-handles.
- Evidence: `docs/design/vj-runtime-option-result-filesystem-is-dir-handle-contract-2026-08-31.md`, `tests/misc/testFsIsDirHandleResult.vj`, `tests/misc/testFsIsDirHandleResultInvalid.vj`, and `scripts/checks/runtime/check_vj_fs_is_dir_handle_result_vm_native.sh`; the focused script passed real temporary file/directory kind checks, closed-handle retention, and `fs/isDirHandle/invalidHandle` rows through source-backed VM and native lanes.
- Root cause: the legacy type predicate collapsed a non-handle failure and a file false result into one boolean; the checked owners now preserve handle kind after close and classify only absent handles as invalid.
- Scope: this closes only the filesystem isDirHandle Result boundary slice. Remaining resource-boundary migration, cancellation/fatal-error expansion, and the aggregate P3-01 gate remain open.

### Stage12.82 P3-01 cancellation and fatal-error evidence - 2026-08-31
- [x] The canonical outcome matrix keeps success as `Result::Ok`, absence as `Option::None`, retryable failure as `Result::Err`, thrown fatal values as rejected Promises, and cancellation as a terminal Future state in both VM and native lanes.
- Evidence: `docs/design/vj-runtime-option-result-cancellation-fatal-contract-2026-08-31.md`, `tests/misc/testStdResultCancellationFatalContract.vj`, `tests/misc/testStdResultAsyncInvalid.vj`, and `scripts/checks/language/concurrency/check_vj_std_result_cancellation_fatal_vm_native.sh`; the focused checker passed the positive five-outcome fixture and rejected the invalid concrete Result payload in VM and native compilation.
- Root cause: the P3-01 evidence was previously distributed across separate Result, Promise, and task fixtures without one checked outcome matrix; the new source-backed fixture observes each owning terminal boundary directly and preserves their distinct representations.
- Scope: this closes only the P3-01 cancellation/fatal-error evidence slice. The aggregate P3-01 gate and later runtime ownership, event-loop, and release gates remain open.

### Stage12.83 P3-01 aggregate evidence gate - 2026-08-31
- [x] The maintained P3-01 Option/Result surface has positive and negative VM/native evidence for canonical representation, construction/matching, serialization, FFI, async, ignored-result policy, process Option, filesystem/network/database/package boundaries, and cancellation/fatal outcomes.
- Evidence: the focused P3-01 checker set passed all available filesystem/network Result scripts, the process aggregate VM/native matrix, async/await and Promise P1-P3 checkers, `test-ffi` with `31/31`, the database inventory with 41 public functions, the cancellation/fatal checker, and direct VM/native canonical/database fixtures. The aggregate negative rows rejected invalid Result construction, invalid matching, invalid propagation, ignored Result, and invalid async payloads; serialization rejection and transport/error negatives also passed their runtime contracts.
- Root cause: P3-01 evidence had been recorded as independent cells without a single gate that checked the complete maintained surface; this checkpoint binds those existing owner checks and the new cancellation/fatal matrix into one evidence decision without adding a compatibility path.
- Scope: P3-01 is closed. The fresh full-suite run still has three unrelated W15 midend integration failures, which remain a separate open regression; P3-02 resource ownership is the next ordered runtime task.

### Stage12.84 P3-02 externally-owned handle inventory - 2026-08-31
- [x] The maintained VM/native externally-owned handle classes have one cross-layer inventory with owner, acquisition, release, state, and explicit boundary exclusions.
- Evidence: `docs/design/vj-runtime-resource-handle-inventory-contract-2026-08-31.md` and `scripts/checks/runtime/check_vj_resource_handle_inventory_contract.py`; the checker passed all source owner/release anchors and rejected GC-object, snapshot-handle, and vendor-handle rows. Existing VM/native or C++ lanes passed positive and negative observations for filesystem open/close, socket loopback failure, process lifecycle, task close, database close/result release, typed collection release, and FFI cleanup.
- Root cause: the prior `VJLANG-LT-019.1` inventory covered public VJ resource APIs but did not bind native HTTP/TCP ids, FFI objects, async records, compiler workers, watchers, or debug-server streams to the Runtime Superset owner map. The new contract closes that cross-layer inventory gap without changing an API or adding a compatibility path.
- Scope: this closes only the first P3-02 inventory child. The ownership state machine, deterministic cleanup, invalid-use diagnostics, transfer boundaries, and full P3-02 evidence gate remain open.

### Stage12.85 P3-02 ownership state vocabulary - 2026-08-31
- [x] The runtime defines one `Owned`/`Borrowed`/`Moved`/`Closed`/`Invalid` lifecycle vocabulary for externally-owned handles without collapsing domain error shapes or adding a global release API.
- Evidence: `include/vj/runtime/ownership.hpp`, `docs/design/vj-runtime-resource-handle-state-contract-2026-08-31.md`, and `scripts/checks/runtime/check_vj_resource_handle_state_contract.py`; the source checker and C++20 enum static assertions passed. Existing VM/native or C++ resource lanes passed positive and negative lifecycle observations for filesystem, sockets, processes, tasks, database handles, collections, and FFI.
- Root cause: each owner previously exposed its own `closed`, `reaped`, slot, retain/release, or joined state with no shared lifecycle vocabulary. `HandleState` records the common semantics directly in the ownership header while leaving domain-specific cleanup and error contracts in place.
- Scope: this closes only the P3-02 state vocabulary child. Deterministic cleanup, invalid-use diagnostics, ownership transfer, and the full P3-02 evidence gate remain open.

### Stage12.86 P3-02 native socket deterministic cleanup - 2026-08-31
- [x] Runtime teardown deterministically closes and removes abandoned native TCP/UDP socket records, while explicit close continues to use the same descriptor-release owner.
- Evidence: `docs/design/vj-runtime-resource-handle-cleanup-contract-2026-08-31.md`, `tests/runtime/test_native_runtime_strings.cpp` (`VJ_SOCKET_CLEANUP_ONLY=1`), the focused native runtime test (`1 total, 1 passed, 0 failed`), and `scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh`; the focused native ABI test passed abandoned-listener cleanup, stale-token rejection, port rebinding, explicit rebound close, and repeated cleanup, and the VM/native socket loopback/failure matrix passed.
- Root cause: `NativeSocketRecord` had explicit-close behavior but no registry cleanup owner or runtime-shutdown registration, leaving abandoned records outside the ordered native teardown transaction.
- Scope: this closes only the native socket cleanup slice of P3-02 deterministic cleanup. Filesystem, process, database, FFI, task, worker, watcher, debug-server, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.87 P3-02 native filesystem deterministic cleanup - 2026-08-31
- [x] Runtime teardown deterministically closes and removes abandoned native file/directory records, while explicit close continues to use the same release owner.
- Evidence: `docs/design/vj-runtime-resource-handle-filesystem-cleanup-contract-2026-08-31.md`, `tests/runtime/test_native_runtime_strings.cpp` (`VJ_FS_CLEANUP_ONLY=1`), the focused native runtime test (`1 total, 1 passed, 0 failed`), and `scripts/checks/runtime/check_vj_fs_open_result_vm_native.sh`; the focused native ABI test passed abandoned-file cleanup, stale-token rejection, same-path reopen, explicit reopened-file close, temporary-path removal, and repeated cleanup, and the VM/native open Result matrix passed positive and invalid-handle rows.
- Root cause: `NativeFsHandleRecord` already had a cleanup owner, but `native_fs_register` did not register runtime shutdown, so cleanup depended on another native resource having registered the process hook.
- Scope: this closes only the native filesystem cleanup slice of P3-02 deterministic cleanup. Processes, databases, FFI, tasks, workers, watchers, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.88 P3-02 native process deterministic cleanup - 2026-08-31
- [x] Runtime teardown reaps or terminates abandoned native processes, closes owned channel descriptors, and removes process records, while explicit close shares the same locked release owner.
- Evidence: `docs/design/vj-runtime-resource-handle-process-cleanup-contract-2026-08-31.md`, `tests/runtime/test_native_runtime_strings.cpp` (`VJ_PROCESS_CLEANUP_ONLY=1`), the focused native runtime test (`1 total, 1 passed, 0 failed`), and `scripts/checks/language/check_vj_process_matrix_vm_native.sh`; the focused native ABI test passed abandoned `/bin/cat` channel cleanup, stale channel/process/close rejection, and repeated cleanup, and the VM/native process positive, negative, and shell-rejection rows passed.
- Root cause: process acquisition admitted `NativeProcessRecord` instances without registering runtime shutdown, and no registry cleanup owner reaped abandoned children or cleared channel descriptors.
- Scope: this closes only the native process cleanup slice of P3-02 deterministic cleanup. Database, FFI, task, worker, watcher, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.89 P3-02 native database deterministic cleanup - 2026-08-31
- [x] Aggregate runtime teardown invokes the native database owner to release statements/results before connections and pools, reset tables, and reject stale handles.
- Evidence: `docs/design/vj-runtime-resource-handle-database-cleanup-contract-2026-08-31.md`, `tests/runtime/test_native_runtime_strings.cpp` (`VJ_DB_CLEANUP_ONLY=1`), the focused native runtime test (`1 total, 1 passed, 0 failed`), and the direct source-backed VM/native `tests/misc/testDbCloseAbandoned.vj` run; the focused native test passed abandoned SQLite cleanup, zero active handles, stale-close rejection, and repeated cleanup, and the VM/native fixture passed. The composite `check_vj_db_close_abandoned_vm_native.sh` additionally passed its contract and fixture rows but its final unrelated `zig build test-vm` step remains blocked by the stale local Zig cache runner.
- Root cause: database cleanup existed only behind the database-local atexit hook and was not part of the aggregate native runtime teardown transaction.
- Scope: this closes only the native database cleanup slice of P3-02 deterministic cleanup. FFI, task, worker, watcher, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.90 P3-02 FFI context RAII cleanup - 2026-08-31
- [x] VM-local FFI contexts have a move-only RAII owner whose scope cleanup releases context-owned libraries, types, and functions without adding a global release path.
- Evidence: `docs/design/vj-runtime-resource-handle-ffi-raii-contract-2026-08-31.md`, `include/vj/ffi_view.hpp`, `tests/unit/test_cpp20_runtime.cpp`, and the C++20 runtime context test plus existing FFI suite/static assertions; the context registry test passed with `FfiContextGuard` owning cleanup at scope exit.
- Root cause: no implementation defect required a new global registry; the missing evidence was that the maintained RAII owner was not used by the runtime context test, which still manually destroyed the context.
- Scope: this closes only the FFI RAII cleanup slice of P3-02 deterministic cleanup. Async tasks, workers, watchers, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.91 P3-02 async/task RAII cleanup - 2026-08-31
- [x] Future, promise, and executor wrappers have explicit shared-retain or move-only RAII cleanup semantics, with native task registry cleanup kept as a separate owner.
- Evidence: `docs/design/vj-runtime-resource-handle-async-raii-contract-2026-08-31.md`, `include/vj/async_view.hpp`, `tests/runtime/test_async.cpp`, and `zig build test-async`; the focused async suite passed `62/62`, including FutureGuard behavior, PromiseGuard/ExecutorGuard move transfer and scope cleanup, cancellation, executor shutdown, queued-task release, and worker completion.
- Root cause: no runtime owner defect required a new global cleanup path; the missing evidence was that PromiseGuard and ExecutorGuard scope/move behavior was not exercised by the async test suite.
- Scope: this closes only the async/task RAII cleanup slice of P3-02 deterministic cleanup. Workers, watchers, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.92 P3-02 compiler-worker RAII cleanup - 2026-08-31
- [x] Host compiler worker pools have an explicit move-only RAII owner whose scope cleanup joins workers and releases queued inputs, unpolled result artifacts, and payloads.
- Evidence: `docs/design/vj-runtime-resource-handle-compiler-worker-raii-contract-2026-08-31.md`, `include/vj/compiler_worker_view.hpp`, `src/compiler/compiler_worker.cpp`, and `tests/compiler/test_compiler_worker.cpp`; the focused native compiler-worker suite passed `3/3`, including the existing cancellation negative path.
- Root cause: no worker cleanup implementation defect required a new owner; the missing evidence was that the maintained `CompilerWorkerPoolGuard` was not exercised through move and scope cleanup with an unpolled result.
- Scope: this closes only compiler-worker RAII cleanup. The pool is host-only and has no VM ownership ABI; watchers, debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.93 P3-02 watcher and hot-reload RAII cleanup - 2026-08-31
- [x] File watcher and hot-reload handles have move-only RAII owners whose scope cleanup stops and joins watcher threads before releasing platform handles and callback-dependent state.
- Evidence: `docs/design/vj-runtime-resource-handle-watcher-raii-contract-2026-08-31.md`, `include/vj/hot_reload_view.hpp`, `src/runtime/hot_reload.cpp`, `tests/runtime/test_hot_reload.cpp`, and `build/tests/midend_backend_runtime.zig`; focused `test-hot-reload` passed `19/19` with real VM/platform watcher paths and existing positive/negative coverage.
- Root cause: the ownership wrappers already existed, but their move/scope behavior was untested and the standalone test target omitted runtime shutdown, yyjson, memory-profile, diagnostic-profile, and optional-backend-integrity owners required by the linked VM path.
- Scope: this closes only watcher/hot-reload RAII cleanup. Debug-server resources, invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.94 P3-02 debug-server RAII cleanup - 2026-08-31
- [x] Debug-server ownership has a move-only RAII owner whose scope cleanup exercises cancellation, VM execution-thread join, diagnostics-session close, listener unregister, breakpoint storage release, and owned TCP cleanup through the existing destroy path.
- Evidence: `docs/design/vj-runtime-resource-handle-debug-server-raii-contract-2026-08-31.md`, `include/vj/debug_server_view.hpp`, `src/debug/debug_server.cpp`, `src/runtime/runtime_layout.cpp`, `tests/debug/test_diagnostics_abi.cpp`, and `build/tests/midend_backend_runtime.zig`; the focused diagnostics ABI suite passed with the installed debug backend, including existing invalid/unsupported request negatives.
- Root cause: the guard existed without runtime coverage, and standalone diagnostics tests could not load the formally installed backend because runtime layout ignored `VJ_ARTIFACT_ROOT` and the test step did not depend on install.
- Scope: this closes only debug-server RAII cleanup. Invalid-use diagnostics, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.95 P3-02 task invalid-use diagnostics - 2026-08-31
- [x] Closed native task tokens emit the stable `invalid` state and reject live-task operations without dereferencing released records.
- Evidence: `docs/design/vj-runtime-resource-handle-invalid-use-task-contract-2026-08-31.md`, `src/runtime/vj_native_task.cpp`, `stdlib/std/task.vj`, `tests/misc/testTaskCloseAbandoned.vj`, and `scripts/checks/workflow/check_vj_task_close_matrix.sh`; the task-close matrix passed on source-backed VM and separately built native executable with abandoned/completed close and repeated-close negatives.
- Root cause: the native owner already removed closed records and returned `invalid`, but the VM owner routed closed task-shaped values through the live-task type-error helper; the canonical VM/native fixture also did not assert the post-close diagnostic state.
- Scope: this closes only task-token invalid-use diagnostics. Other resource domains, transfer boundaries, and the aggregate P3-02 gate remain open.

### Stage12.96 P3-02 VM task-boundary ownership transfer - 2026-08-31

- [x] VM task admission makes callee/argument rooting, move-only call-record ownership, and returned-future observation ownership explicit.
- Evidence: `docs/design/vj-runtime-resource-handle-task-transfer-contract-2026-08-31.md`, `include/vj/runtime/ownership.hpp`, `include/vj/vm.hpp`, `src/vm/vm.cpp`, `tests/vm/test_vm.cpp`, and `scripts/checks/runtime/check_vj_runtime_task_transfer_contract.py`; the static contract checker passed. The fresh VM test binary compiled and passed every task-bridge row through the queued-closure GC positive and cancelled-before-pump negative before an unrelated pre-existing mid-tier shape assertion aborted the larger `test-vm` runner. `scripts/checks/workflow/check_vj_task_vm_native_parity.sh` passed the source-backed task lifecycle, failure, cancellation, timeout, close, and cross-module rows through VM and separately built native artifacts.
- Root cause: `VjVMTaskCall` and its release paths already owned admission roots, but the shared ownership vocabulary and public task-submit contract did not state that transfer, and the task test did not prove the returned future moving into a caller owner. The contract and test now bind the existing owner path directly without adding a release shim or extending caller-storage lifetime.
- Scope: this closes only the VM task boundary of P3-02 ownership transfer. Worker, FFI, snapshot boundaries, deterministic evidence aggregation, and the remaining P3-02 parent children remain open.

### Stage12.97 P3-02 compiler-worker result transfer - 2026-08-31

- [x] Compiler-worker input, result artifact, and payload ownership transfers are explicit at queue, poll, and `take_payload` boundaries.
- Evidence: `docs/design/vj-runtime-resource-handle-worker-transfer-contract-2026-08-31.md`, `include/vj/runtime/ownership.hpp`, `include/vj/compiler_worker.hpp`, `include/vj/compiler_worker_view.hpp`, `src/compiler/compiler_worker.cpp`, `tests/compiler/test_compiler_worker.cpp`, and `scripts/checks/runtime/check_vj_runtime_worker_transfer_contract.py`; the static checker passed and the focused native suite passed `4/4`, including the payload second-take negative and queued-generation cancellation. VM evidence is not applicable because `VjCompilerWorkerPool` has no VJ VM ownership ABI.
- Root cause: the worker owner already implemented input destruction and payload detachment, but the shared ownership vocabulary and public result-transfer contract did not classify those moves, and no test proved caller payload release after `take_payload` without artifact double-destruction. The contract, static assertions, and focused test bind the existing owner paths directly.
- Scope: this closes only the compiler-worker result transfer slice of P3-02 ownership transfer. FFI, snapshot boundaries, deterministic evidence aggregation, and the remaining P3-02 parent children remain open.

### Stage12.98 P3-02 FFI ownership transfer - 2026-08-31

- [x] FFI context/descriptors use explicit move ownership while VJ value words and function signatures retain borrowed ownership rules.
- Evidence: `docs/design/vj-runtime-resource-handle-ffi-transfer-contract-2026-08-31.md`, `include/vj/runtime/ownership.hpp`, `include/vj/ffi.hpp`, `include/vj/ffi_view.hpp`, `src/runtime/ffi.cpp`, `tests/unit/test_cpp20_runtime.cpp`, `tests/runtime/test_ffi.cpp`, and `scripts/checks/runtime/check_vj_runtime_ffi_transfer_contract.py`; the static checker passed, `test-ffi` passed `31/31`, and the fresh C++20 runtime wrapper suite passed `7392/7392`. Positive context move/registration and borrowed `FFI_TYPE_VJ_VALUE` rows plus unsupported raw-struct ABI negatives passed. VM evidence is not applicable to this host FFI C ABI owner.
- Root cause: the existing FFI implementation already had context-owned registered descriptors and non-retaining `FFI_TYPE_VJ_VALUE` marshalling, but those transfer/borrow rules were not classified in the shared ownership vocabulary or exercised through a moved context owner. The contract, static assertions, public comments, and focused move evidence bind the owner paths directly.
- Scope: this closes only the FFI transfer slice of P3-02 ownership transfer. Snapshot boundaries, deterministic evidence aggregation, and the remaining P3-02 parent children remain open.

### Stage12.99 P3-02 Workflow snapshot ownership transfer - 2026-08-31
- [x] Workflow snapshot creation/deserialization/load are move-only caller-owned results; serialize buffers, restore inputs, and state-store save inputs are borrowed, and store persistence copies the payload.
- Evidence: `docs/design/vj-runtime-resource-handle-snapshot-transfer-contract-2026-08-31.md`, `include/vj/runtime/ownership.hpp`, `include/vj/workflow_runtime.hpp`, `include/vj/workflow_runtime_view.hpp`, `include/vj/workflow_state_store.hpp`, `tests/workflow/test_workflow_source_vm_map_compensation_snapshot.cpp`, `tests/workflow/test_workflow_native_retry_source_host.cpp`, `scripts/workflow/tests/control/retry/source.sh`, and `scripts/checks/runtime/check_vj_runtime_snapshot_transfer_contract.py`; the static checker passed, the fresh VM target passed (`15/15` build steps and executable success), and the native retry/state-store host passed.
- Root cause: the snapshot implementation already had matching destroy functions and borrowed `const*` restore/save parameters, but the maintained C++ ownership vocabulary and both boundary fixtures did not encode or prove the transfer. The contract, compile-time assertions, move-only guards, and undersized-buffer negatives bind the existing owner paths directly; the native gate links the actual Workflow owner library and installed dynamic runtime layout.
- Scope: this closes only the Workflow snapshot transfer slice of P3-02 ownership transfer. Deterministic evidence aggregation and the remaining P3-02 parent children remain open.

### Stage12.100 P3-02 native socket teardown lifetime correction - 2026-08-31
- [x] Native socket registry synchronization and storage survive C++ static destruction until the aggregate runtime `atexit` cleanup owner drains them.
- Evidence: `docs/design/vj-runtime-resource-handle-cleanup-contract-2026-08-31.md`, `src/runtime/vj_native_socket.cpp`, and `scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh`; the pre-fix native fixture reproduced `std::system_error: mutex lock failed: Invalid argument` in `native_socket_cleanup_impl`, and the post-fix VM/native loopback and failure matrix passed.
- Root cause: function-local static `std::mutex` and `std::vector` destructed before the registered aggregate runtime cleanup callback, leaving the callback to lock and iterate destroyed storage. Both registry objects are now process-lifetime owners, matching the existing atexit cleanup boundary.
- Scope: this closes only the native socket teardown lifetime correction. The P3-02 aggregate evidence gate remains open.

### Stage12.101 P3-02 native process teardown lifetime correction - 2026-08-31
- [x] Native process registry synchronization and storage survive C++ static destruction until aggregate runtime `atexit` cleanup reaps abandoned children and closes channels.
- Evidence: `docs/design/vj-runtime-resource-handle-process-cleanup-contract-2026-08-31.md`, `src/runtime/vj_native_process.cpp`, and `scripts/checks/language/check_vj_process_vm_native.sh`; the pre-fix process native fixture reproduced `std::system_error: mutex lock failed: Invalid argument` during teardown, and the post-fix process VM/native basic matrix was rerun after the source fix.
- Root cause: function-local static `std::mutex` and `std::vector<std::unique_ptr<NativeProcessRecord>>` destructed before the registered aggregate runtime cleanup callback, leaving the callback to lock and clear destroyed storage. Both registry objects are now process-lifetime owners.
- Scope: this closes only the native process teardown lifetime correction. The P3-02 aggregate evidence gate remains open.

### Stage12.102 P3-02 process negative evidence source-root correction - 2026-08-31
- [x] The process negative VM/native checker fixes its stdlib source root before compiling the maintained process module.
- Evidence: `scripts/checks/language/check_vj_process_negative_vm_native.sh` and `tests/misc/testProcessNegative.vj`; with the installed module-pack path intentionally unavailable, the checker passed both the VM fixture and separately built native executable after exporting `VJ_STDLIB_PATH` to the repository's `stdlib/std` root.
- Root cause: the checker relied on ambient stdlib discovery, allowing a stale installed module-pack to satisfy `std.process` and produce a false VM-only negative result.
- Scope: this closes only the evidence-harness source-root correction. The P3-02 aggregate evidence gate remains open.

### Stage12.103 P3-02 aggregate evidence gate - 2026-08-31
- [x] The complete P3-02 cross-resource VM/native evidence gate passes with deterministic source selection and teardown-safe native owners.
- Evidence: `scripts/checks/language/check_vj_resource_types_vm_native.sh`; its inventory, ownership, GC-cleanup, invalid-use, and verification contract checks passed, followed by filesystem, socket, process basic/negative/shell-rejection, task close, database abandoned-cleanup, and typed-collection VM/native rows. The gate ran against the fresh ReleaseFast dynamic artifact with an isolated run cache and unavailable semantic/module-pack paths; all rows passed.
- Root cause: the gate previously exposed real native teardown lifetime defects and an evidence-harness source-root ambiguity. Those were fixed in the owning registries and checker; no fallback path or compatibility shim was added.
- Scope: this closes P3-02 Resource ownership and explicit close. P3-03 is now the next ordered program task.

### Stage12.104 P3-03 owner-local frame borrow contract - 2026-08-31
- [x] The owner-local HTTP frame/sink boundary is classified as borrowed before public aggregate materialization, with transport slices borrowed through synchronous entry and response bytes borrowed only through the terminal commit callback.
- Evidence: `docs/design/vj-runtime-http-frame-borrow-contract-2026-08-31.md`, `include/vj/runtime/ownership.hpp`, `include/vj/runtime/vj_http_execution_frame.hpp`, `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_contract.py`, `tests/unit/test_cpp20_runtime.cpp`, `tests/express/nativeFrameRouteServer.vj`, and `tests/express/requestScopeGlobalEscapeServer.vj`; the contract checker passed, fresh-cache `test-cpp20-runtime` passed `8073/8073`, the real native JSON shape-plan listener passed with `frame=1`, the request-scope promotion/escape listener passed, and the raw frame benchmark completed its native lane. The benchmark's ordinary VM source lane also passed; the raw C++ callback ABI has no VM entry and is recorded as native-only rather than claiming unsupported parity.
- Root cause: the owner-local frame/sink ABI already carried borrowed slices and terminal callbacks, but its lifetime and no-aggregate-before-entry rules were not bound to the shared ownership vocabulary or a checked contract document. The new classification and compile-time assertions bind the existing owner path directly without retaining borrowed views or adding a compatibility path.
- Scope: this closes only the P3-03 borrowed-view definition slice. Global/heap/detached-task/post-request escape rejection, borrowing across `await`, fallback/deoptimization reconstruction, and the real VJBlog `/api/posts` aggregate evidence gate remain open.

### Stage12.105 P3-03 borrowed view escape rejection - 2026-08-31
- [x] Borrowed frame/sink roots are rejected when retained in global/heap/aggregate storage, closures, returns, or unknown/interface calls; trusted `std/net` accessors and terminal response calls remain allowed.
- Evidence: `src/ir/ir_builder.cpp`, `src/semantic/net_mw_builtin_contracts.hpp`, `src/semantic/express_function_effect_contracts.hpp`, `include/vj/runtime/ownership.hpp`, `include/vj/runtime/vj_http_execution_frame.hpp`, `tests/unit/test_cpp20_runtime.cpp`, `docs/design/vj-runtime-http-frame-borrow-contract-2026-08-31.md`, `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_contract.py`, and `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_escape_vm_native.sh`. Static contract checks passed; fresh-cache C++20 runtime tests passed `7981/7981`; a fresh ReleaseFast artifact accepted the existing native frame route; global, closure, and unknown-call negative fixtures failed in both VM and native compilation; the benchmark completed ordinary VM source and `vj-raw-frame-native` (`2861.998 req/s`) lanes.
- Root cause: raw pointer parameters previously flowed through generic IR stores, closures, returns, and calls while escape analysis only informed optimization. The IR builder now propagates borrowed roots and fails at the owning boundary; standard-library effect contracts identify the only allowed frame/sink consumers by resolved module path and qualified export name.
- Scope: this closes only P3-03 borrowed-view escape rejection. Borrowing across `await`, fallback/deoptimization reconstruction, and the real VJBlog `/api/posts` aggregate evidence gate remain open.

### Stage12.106 P3-03 borrow-across-await rule - 2026-08-31
- [x] Raw frame/sink borrowed roots cannot enter an async activation; required post-await data must be explicitly promoted to an owned managed value because the synchronous owner has no suspended-frame lifetime state.
- Evidence: `src/ir/ir_builder.cpp`, `include/vj/runtime/ownership.hpp`, `include/vj/runtime/vj_http_execution_frame.hpp`, `tests/unit/test_cpp20_runtime.cpp`, `docs/design/vj-runtime-http-frame-borrow-contract-2026-08-31.md`, `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_contract.py`, `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_escape_vm_native.sh`, and `tests/express/nativeFrameAwaitEscapeInvalid.vj`. Fresh-cache C++20 runtime tests passed `7862/7862`; the async pointer negative failed in both native and VM compilation with the ownership diagnostic; the existing async control-flow VM fixture passed `ASYNC_AWAIT_CONTROL_FLOW_OK`; and a fresh ReleaseFast benchmark completed the VM source and `vj-raw-frame-native` (`3553.581 req/s`) lanes.
- Root cause: the owner-local frame ABI has only synchronous borrow validity, while async lowering creates a suspendable activation. Allowing the raw pointer through would create an unowned lifetime extension, so the IR builder now rejects the combination directly; no implicit copy or compatibility shim is introduced.
- Scope: this closes only the P3-03 borrow-across-await rule. Fallback/deoptimization reconstruction and the real VJBlog `/api/posts` aggregate evidence gate remain open.

### Stage12.107 P3-03 fallback/deoptimization reconstruction - 2026-08-31
- [x] Unsupported/unplanned handlers stay on `managed_aggregate`; a selected sidecar failure performs one owner-record reconstruction and invokes the retained ordinary handler once, while a pure frame-only failure remains terminal through the managed error path.
- Evidence: `docs/design/vj-runtime-http-frame-borrow-contract-2026-08-31.md`, `include/vj/runtime/vj_http_execution_frame.hpp`, `src/runtime/vj_native_net.cpp`, `tests/unit/test_cpp20_runtime.cpp`, `scripts/checks/runtime/check_vj_runtime_http_frame_borrow_contract.py`, and `scripts/checks/product/check_native_http_json_shape_plan.sh`. Fresh-cache `test-cpp20-runtime` passed `7877/7877`; the current-source ReleaseFast dynamic native listener passed the supported frame routes and `/mismatch/42` aggregate fallback response, with `request method=GET uri=/mismatch/42 frame=0 entry=managed_aggregate fallback=unplanned_route`; the native middleware plan also passed; and the VM route-builder control passed.
- Root cause: the callback had only an implicit canonical fallback for routes absent from the plan, and a failed borrowed frame call could cancel an untouched sink without reconstructing the managed owner state. The route contract is now explicit and the callback promotes the same frame context once, without rereading transport data or retrying the borrowed entry.
- Scope: this closes only the P3-03 fallback/deoptimization definition slice. The real VJBlog `/api/posts`, middleware/error/async/abort, and request-scope aggregate evidence gate remains open.

### Stage12.108 P3-03 split-worker source hydration - 2026-08-31
- [x] Split module-cache workers hydrate interface-only modules through private mutable loader/cache ownership while keeping the shared semantic graph read-only.
- Evidence: `src/main.cpp`; current ReleaseFast source-backed VJBlog migration rebuilt 31 modules from a clean run-cache and completed successfully, the module-loader negative/edge suite passed `60/60` plus `35/35`, and the real VJBlog native and VM/source `/api/posts` lanes each returned four HTTP 200 responses with clean shutdown. The source lane rebuilt all 84 modules through the worker path without disabling run-cache.
- Root cause: `run_compile_module_worker` passed a read-only loader view into `run_compile_single_module_bytecode`, whose interface-only native-tier hydration called the mutation-only `module_loader_reload`; the target was also incorrectly passed the CLI entry as an import caller, triggering the self-import guard in an isolated loader. The worker now owns an isolated mutable loader/cache for hydration, and the canonical target load is a root request with no caller path.
- Scope: this closes only the split-worker hydration correction needed for P3-03 evidence collection. The real VJBlog middleware, error, async, abort, request-scope, and aggregate evidence rows remain open.

### Stage12.109 P3-03 VJBlog middleware native parity - 2026-08-31
- [x] Real VJBlog middleware behavior is preserved by the native route plan for request IDs, security/cache headers, configured-origin preflight, and disallowed-origin rejection.
- Evidence: `src/runtime/vj_native_net.cpp`, `tests/unit/test_cpp20_runtime.cpp`, `vjblog/src/api/transport.vj`, and real VJBlog listener observations. Source-backed VM observed `/health` 200 with request ID and security headers, `/api/posts` 200 with request ID and `Cache-Control: no-store`, configured-origin `OPTIONS /api/posts` 204, and disallowed origin 403 `origin_not_allowed`; the separately rebuilt native listener passed the same four checks (`4/4`) on the same provisioned runtime, with route-plan trace proving managed app middleware ran before both planned routes. Isolated `test-cpp20-runtime` passed `7870/7870`; native API/migration rebuild passed.
- Root cause: native listener startup read `App` settings/locals fields instead of cached header fields, and the route-plan direct-handler branch skipped managed app middleware. The listener now reads cached fields 8/9 and routes planned requests with managed middleware through the owner-local middleware path before the handler.
- Scope: this closes only the P3-03 real VJBlog middleware row. Error, async, abort, request-scope escape, and the complete aggregate VM/native gate remain open.

### Stage12.110 P3-03 VJBlog error parity - 2026-08-31
- [x] Real VJBlog error behavior is preserved for unknown routes, unsupported methods, and a route-level validation error on VM/source and native listeners.
- Evidence: with the same provisioned temporary runtime, source-backed VM returned 404 `not_found` for `/api/does-not-exist`, 405 `method_not_allowed` for `POST /api/posts`, and 400 `invalid_query` for `/api/search`; native returned the same three status/code pairs (`3/3`). VM and native error responses preserved the expected JSON bodies and no-store/security response policy; native route-plan trace recorded `managed_aggregate fallback=unplanned_route` for each canonical error dispatch.
- Root cause: the error path must remain in the canonical aggregate dispatcher when no exact native route is planned; the integrated callback already follows this owner-local fallback, and this listener evidence locks the behavior without adding a native error implementation.
- Scope: this closes only the P3-03 real VJBlog error row. Async rejection, abort, request-scope escape, and the complete aggregate VM/native gate remain open.

### Stage12.111 P3-03 real VJBlog async route evidence - 2026-09-01
- [x] Real VJBlog async handler success and rejection behavior is proven on VM/source and native listener lanes.
- Evidence: `vjblog/tests/integration/testAsyncRouteHttpServer.vj` reuses `buildBlogApiApplication`, its real middleware/error stack, and VJBlog transport response helpers. `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh` performed a fresh migration and isolated VM/native listener runs; both lanes returned HTTP 200 with the expected JSON `route`/`path` body after timer-backed `await`, and HTTP 500 with `ROUTE_HANDLER_RUNTIME_ERROR` for rejected async handler execution. The existing `asyncRouteHandlerContractInvalid` negative also passed in both `build` and `run` lanes.
- Root cause: the VM owner loop only advanced libuv after a request event; an idle poll returned no event and left the timer-backed parked continuation without another owner checkpoint. `src/vm/vm_stdlib_net.cpp` now advances libuv, owner microtasks, VM tasks, and the following microtask checkpoint before leaving an empty poll batch. This fixes the owner loop directly; no synchronous wait, compatibility shim, or alternate response path was added.
- Scope: this closes the real VJBlog async success/rejection row. Abort, request-scope escape, and the complete P3-03 VM/native aggregate gate remain open.

### Stage12.113 P3-03 async route registration ownership split - 2026-08-31
- [x] Register Promise-returning handlers in a dedicated async route table and prevent the synchronous native route plan from claiming them.
- Evidence: `stdlib/express/app.vj`, `stdlib/express/appRoutes.vj`, `stdlib/express/mod.vj`, `stdlib/express/routerCore.vj`, `stdlib/express/routerRegisterCore.vj`, `stdlib/express/router.vj`, and `src/runtime/vj_native_net.cpp` carry `AsyncRouteHandler`, `asyncIndex`, and explicit native-plan exclusion. `tests/express/asyncRouteRegistration.vj` passed fresh ReleaseFast VM run and native build plus execution; the existing sync-API async negative passed in both lanes.
- Root cause: a Promise-returning callable cannot share the synchronous `RouteHandler` direct table or frame/sink route-plan claim. The route record preserves the async owner explicitly, including mounted-router offsets, while the sync plan skips it until continuation ownership is implemented.
- Scope: this closes only registration ownership separation. Async dispatch, request/transport retention, Promise settlement, abort, and the complete P3-03 gate remain open.

### Stage12.114 P3-03 async owner continuation dispatch - 2026-09-01
- [x] Promise-returning route handlers settle through one owner continuation on VM/source and native listener lanes, covering successful response commit and rejected-handler error dispatch.
- Evidence: `stdlib/express/appServer.vj`, `src/vm/vm_stdlib_net.cpp`, `src/vm/net_backend_libhv.cpp`, `src/runtime/vj_native_net.cpp`, `include/vj/ir.hpp`, `src/codegen/lambda_opt.cpp`, and `src/codegen/llvm_backend.cpp`; `tests/express/asyncRouteDispatchServer.vj` plus `scripts/checks/runtime/check_vj_runtime_http_async_route_dispatch.sh` passed `/async` 200 `ASYNC_OK` and `/reject` 500 `ROUTE_HANDLER_RUNTIME_ERROR` on both lanes with a fresh ReleaseFast artifact and isolated run cache. The async route contract negative passed in both lanes, and fresh-cache `zig build test-cpp20-runtime` passed `8078/8078`.
- Root cause: ordinary VJ array allocas lower to opaque runtime handles, so the native closure capture buffer lost earlier captures and the settled continuation observed invalid callable state. The owning codegen path now marks this buffer as native fixed storage, lowers its actual array shape, and boxes string captures before storage; the VM/native transport paths retain the owner writer by connection identity and pump the owner task/microtask sources before callback teardown.
- Scope: this closes only the generic async owner-continuation dispatch slice. The exact real VJBlog async row in Stage12.111, abort, request-scope aggregate evidence, and the complete P3-03 gate remain open.

### Stage12.112 P3-03 owning two-argument value dispatch - 2026-08-31
- [x] Provide an owning two-argument dispatch primitive returning a VJ `any` value for the future async continuation owner.
- Evidence: `stdlib/std/dispatch.vj` exposes `call2Value`; `_call_fn2_value` is present in the semantic contract, VM registration, and LLVM `RET_ANY` mapping. Fresh ReleaseFast VM and native execution of `tests/express/dispatchCall2Value.vj` passed, `zig build test-cpp20-runtime` passed `8000/8000`, and the async route negative contract passed in both lanes.
- Root cause: native closure dispatch returns a typed callable's raw ABI word; the owning `any` boundary must rebox it using the callable's return signature. `native_call_value_impl` now performs that conversion without changing typed direct dispatch.
- Scope: this closes only the value-return prerequisite. Async route admission and Promise-lifetime ownership remain open, so the P3-03 aggregate gate stays unchecked.

### Stage12.115 P3-03 VJBlog client-abort transport ownership - 2026-09-01
- [x] A real client disconnect removes the connection-owned HTTP writer/context, drops an already-batched request before owner dispatch, and rejects a late async response commit on both VM/source and native listener lanes.
- Evidence: `src/vm/net_backend_libhv.cpp`, `src/runtime/vj_native_net.cpp`, `vjblog/tests/integration/testAsyncRouteHttpServer.vj`, and `scripts/checks/product/vjblog/check_vjblog_async_route_http.sh`; the checker performed a fresh migration, successful timer-backed async response, rejected async response, a raw socket client abort against `/api/runtime/async-abort`, and a subsequent `/health` request. Both lanes observed `VJBLOG_ASYNC_ABORT_LATE_COMMIT=false`, remained alive, and returned health 200. The fresh C++20 runtime suite passed `8013/8013`; the async contract and dispatch checkers also passed.
- Root cause: the libhv receive callback previously invoked the registered native owner synchronously, preventing libhv from processing the peer close while an async route was awaiting; its close path also left writer/context entries addressable and the reply path reported success after `HttpResponseWriter::End()` rejected a disconnected channel. The backend now queues owner callbacks through the native owner poll loop, records close ids under the server mutex, removes all connection-owned state, skips aborted queued/batched requests, and requires a connected writer plus a successful terminal `End()` before reporting a commit.
- Scope: this closes only the P3-03 client-abort transport-ownership row. It does not close request-scope aggregate evidence or the complete P3-03 aggregate gate; no synchronous wait, compatibility shim, or alternate response path was added.

### Stage12.116 P3-03 real VJBlog request-scope escape evidence - 2026-09-01

- [x] Real VJBlog request-scope lifecycle passes on VM/source and separately built native listeners: `/api/posts` baseline, local non-escape cleanup, object/array promotion across requests, and unknown-route `not_found` negative.
- Evidence: `vjblog/tests/integration/testRequestScopeHttpServer.vj` and `scripts/checks/product/vjblog/check_vjblog_request_scope_http.sh`; fresh migration and isolated runs passed both lanes, while native profile telemetry asserted request-scope object destruction, boxed promotion, and array escape.
- Scope: this closes only the P3-03 request-scope escape row. The combined real VJBlog middleware/error/async/abort/request-scope aggregate gate remains unchecked.

### Stage12.117 P3-03 aggregate VM/native VJBlog evidence gate - 2026-09-01

- [x] Real VJBlog aggregate evidence is complete for `/api/posts`, middleware, error, async, abort, and request-scope escape on VM/source and separately built native listener lanes.
- Evidence: `check_vjblog_request_scope_http.sh` passed fresh migration, `/api/posts` 200 plus request-id/security/cache headers, configured-origin 204 preflight, local cleanup, object/array retention, and 404 `not_found`; `check_vjblog_async_route_http.sh` passed async 200 success, 500 rejection, raw-socket abort with `VJBLOG_ASYNC_ABORT_LATE_COMMIT=false`, and post-abort health 200. Native profile asserted request-scope cleanup, boxed promotion, and array escape; `zig build test-cpp20-runtime` passed `8017/8017`.
- Scope: this closes the P3-03 aggregate evidence gate. P3-04 is the next ordered task.

### Stage12.118 P3-04 shared middleware continuation state audit - 2026-09-01

- [x] The VJ Express server audit removed the module-level mutable `next()` continuation flag; each middleware-chain invocation owns its local state and dispatch consumes the returned decision.
- Evidence: `stdlib/express/appServer.vj`, `tests/express/testNestedRouterMiddleware.vj`, and the static no-module-global check; VM run and separately built native execution passed continue/halt/mounted-router/error behavior, and `zig build test-cpp20-runtime` passed `8008/8008`.
- Scope: this closes only the P3-04 shared-state audit child. Immutable rules, effects, concurrent/blocking acceptance, and the aggregate P3-04 gate remain open.

### Stage12.119 P3-04 immutable-by-default and explicit mutation markers - 2026-09-01
- [x] The current VJ mutation contract is explicit: `let`, `const`, and function parameters are immutable; `let mut`/`mut` grants mutable binding ownership; `readonly` fields remain immutable under a mutable root; and immutable aggregate roots cannot mutate members or indexes.
- Evidence: `docs/design/vj-runtime-immutable-mutation-contract-2026-09-01.md`, `tests/express/testImmutableMutationMarkers.vj`, and `scripts/checks/runtime/check_vj_runtime_immutable_mutation_vm_native.sh`; the fresh ReleaseFast checker passed the positive explicit-`mut` fixture and four negative fixtures for `const`, `let`, immutable aggregate, and `readonly` field in both VM and separately built native lanes, asserting the owning diagnostics.
- Scope: this closes only the P3-04 immutable-by-default definition cell. Effect metadata, effect-aware diagnostics/JIT admission, concurrent/blocking acceptance, and the aggregate P3-04 gate remain open.

### Stage12.120 P3-04 function-effect metadata carrier - 2026-09-01
- [x] The semantic/IR carrier now exposes `pure`, `mutating`, `blocking`, `async`, `unsafe/native`, and `resource-consuming` effect bits, with zero reserved for conservative `UNKNOWN`; builtin contract metadata is copied to `Symbol` and then to IR function references.
- Evidence: `include/vj/function_effect.hpp`, `src/semantic/builtin_contract_types.hpp`, `include/vj/symbol_table.hpp`, `include/vj/ir.hpp`, and the focused `test_w15_function_effect_metadata_reaches_ir_function_refs` test. The test passed all six-bit and unknown-negative assertions, pure string-contract classification, and Symbol-to-IR propagation. Current Debug VM execution and separately built native execution of `tests/express/testCallableNameContract.vj` passed; `zig build test-cpp20-runtime` passed `8010/8010`.
- Scope: this closes only the metadata-carrier cell. Effect-aware semantic diagnostics, blocking-listener rejection, JIT admission, broader owner classification, and the aggregate P3-04 gate remain open.

### Stage12.121 P3-04 async blocking-effect semantic diagnostic - 2026-09-01

- [x] `_process_wait_for` now owns explicit `BLOCKING | UNSAFE_NATIVE`
  metadata, and async/await semantic validation rejects direct blocking calls
  before async desugaring while preserving conservative unknown effects.
- Evidence: `src/semantic/process_builtin_contracts.hpp`,
  `src/semantic/semantic_analyzer.cpp`,
  `tests/misc/testAsyncEffectMetadata.vj`,
  `tests/bugs/testAsyncBlockingCallInvalid.vj`, and
  `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh`;
  the VM/native checker passed its positive and diagnostic-negative lanes, and
  current-source `zig build test-cpp20-runtime` passed `7887/7887`.
- Scope: this closes only the async semantic-diagnostic slice. Public-wrapper
  effect propagation, listener-specific admission, JIT admission, concurrent
  access evidence, and the aggregate P3-04 gate remain open.

### Stage12.122 P3-04 effect-aware native-tier admission - 2026-09-01
- [x] Direct local-leaf native-tier admission requires a known IR function
  reference with exactly the `PURE` effect mask; unknown and every
  non-pure/combined mask remain on managed execution.
- Evidence: `src/vm/vm.cpp` reads `IRValue::function_effects` before admitting
  the local-leaf call. The C++20 runtime test's loaded-module negative
  preserved the managed result, reached `native_promotion_attempted`, left
  `native_entry == nullptr`, and produced the trace record
  `effectAdmissionEntry`, `invocations=1000`,
  `reason=function_effect_not_pure`; the pure local-leaf control still
  promoted. Current-source `zig build test-cpp20-runtime
  --cache-dir /tmp/vj-runtime-p304-jit-effects-3` passed `9925/9925`.
- Scope: this is VM native-tier admission evidence, not AOT evidence. It
  closes only the JIT-admission slice; listener-specific blocking admission,
  public-wrapper propagation, concurrent access, broader owner classification,
  and the aggregate P3-04 gate remain open.

### Stage12.123 P3-04 lexical std.path effect classification - 2026-09-01
- [x] Classify lexical path builtins as `PURE` while keeping filesystem-aware resolution builtins `UNKNOWN`.
- Evidence: `src/semantic/path_builtin_contracts.hpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/misc/testPathModule.vj`, `tests/misc/testStdPathResolveWithin.vj`, and `scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh`. The W15 owner test verifies contract-row, `Symbol`, and IR function-reference propagation for `_path_normalize`, plus the conservative unknown row and IR reference for `_path_resolve_symlinks`. The lexical path fixture passed VM and separately built native execution; the filesystem-aware fixture checker passed both VM and native lanes.
- Root cause: every path contract row defaulted to `UNKNOWN`, so semantic and JIT consumers could not distinguish lexical computation from filesystem access. The owner table now declares the classification directly; no name-derived fallback, wrapper, or compatibility path was added.
- Scope: this closes only the lexical `std.path` classification slice. Public-wrapper propagation, listener-specific admission, concurrent access, broader builtin owner classification, and the aggregate P3-04 gate remain open.

### Stage12.124 P3-04 startup trace activation-state audit - 2026-09-01
- [x] Complete the VJBlog startup activation shared-state audit with VM/native runtime parity.
- Evidence: `vjblog/src/api/appBootstrap.vj` captures `startedAtMs` per activation and has no module-level `startupStartedAtMs`; `src/codegen/llvm_backend.cpp` and native fs runtime install the compiled source path before VJ main; `src/runtime/vj_native_json.cpp` classifies native object/array handles before scalar tags; `vjblog/config/app.vj` no longer caches shallow string-bearing `BlogConfig` values in module state. Focused VM/native probes, native O0/O2 template rendering, fresh native O2 VJBlog auth, current VM auth, `zig build`, and C++20 runtime tests passed; the latter passed `9903/9903`.
- Root causes fixed in owning paths: module-global startup timing, scalar-first native handle classification, executable-based native `fs.scriptDir()`, and shallow string-bearing `BlogConfig` module cache. No workaround, shim, fallback, alias, or compatibility path was added.
- Scope: closes only Stage12.124; P3-04 effect metadata/diagnostics/JIT admission, public-wrapper propagation, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.125 P3-04 trusted public std.path effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.path` wrappers while keeping project-local lookalikes and filesystem-aware exports conservative.
- Evidence: `src/semantic/path_function_effect_contracts.hpp` and the semantic import owner cover named, namespace, and re-exported imports. Midend tests passed the `PURE` lexical wrapper, IR propagation, `UNKNOWN` filesystem-aware wrapper, and project-local path negative. `tests/misc/testStdPathEffectPropagation.vj` passed VM and separately built native O2; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: the public wrapper import had no trusted module/export effect owner, despite its private builtin having one. Metadata is now assigned only from the canonical resolved stdlib path and export name; no name-only inference, shim, fallback, or alias was added.
- Scope: closes only Stage12.125. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.126 P3-04 trusted public std.string effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.string` wrappers while retaining conservative UNKNOWN for unclassified exports and lookalike modules.
- Evidence: `src/semantic/string_function_effect_contracts.hpp` and the semantic import owner cover named, namespace, and re-exported imports. Midend tests passed the `PURE` wrapper, IR propagation, unclassified export negative, and project-local module negative. `tests/misc/testStdStringEffectPropagation.vj` passed VM and separately built native O2; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: the public string wrapper import had no trusted canonical owner, despite pure private builtin rows. Metadata is now assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.126. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.127 P3-04 trusted public std.math effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.math` deterministic wrappers while retaining conservative UNKNOWN for random-state operations and lookalike modules.
- Evidence: `src/semantic/math_function_effect_contracts.hpp` and the semantic import owner cover named, namespace, and re-exported imports. Midend tests passed the `PURE` wrapper, IR propagation, random-state negative, and project-local module negative. `tests/misc/testStdMathEffectPropagation.vj` passed VM and separately built native O2; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: the public math wrapper import had no trusted canonical owner, while random-state mutation had no approved classification. Metadata is now assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.127. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate P3-04 gate remain open.

### Stage12.128 P3-04 trusted public std.array observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.array` read-only observations while retaining conservative UNKNOWN for updates, reordering, and lookalike modules.
- Evidence: `src/semantic/array_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` observation, IR propagation, update negative, and project-local module negative. `tests/misc/testStdArrayEffectPropagation.vj` passed VM and separately built native O2; with all four public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9878/9878`.
- Root cause: the public array wrapper import had no canonical trusted owner, while update/reordering ownership had no approved immutable classification. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.128. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.129 P3-04 trusted public std.bytes value effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.bytes` local value operations while retaining conservative UNKNOWN for in-place updates and lookalike modules.
- Evidence: `src/semantic/bytes_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` local operation, IR propagation, update negative, and project-local module negative. `tests/misc/testStdBytesEffectPropagation.vj` passed VM and separately built native O2; with all five public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9894/9894`.
- Root cause: the public bytes wrapper import had no canonical trusted owner, while in-place mutation had no approved aliasing classification. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.129. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.130 P3-04 trusted public std.object observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.object` local observations while retaining conservative UNKNOWN for creation, in-place updates, and lookalike modules.
- Evidence: `src/semantic/object_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` observations, IR propagation, update negative, and project-local module negative. `tests/misc/testStdObjectEffectPropagation.vj` passed VM and separately built native O2; with all five public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9896/9896`.
- Root cause: the public object wrapper import had no canonical trusted owner, while creation and mutation had no approved ownership classification. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.130. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.131 P3-04 trusted public std.collections observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.collections` read-only map, set, and vector observations while retaining conservative UNKNOWN for creation, updates, deletion, clearing, release, and lookalike modules.
- Evidence: `src/semantic/collections_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` observations, IR propagation, update negative, and project-local module negative. `tests/misc/testStdCollectionsEffectPropagation.vj` passed VM and separately built native O2; with all six public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9904/9904`.
- Root cause: the public collections wrapper import had no canonical trusted owner, while mutable handle ownership and release had no approved classification. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.131. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.132 P3-04 trusted public `std.markdown.renderHtml` transformation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.markdown.renderHtml` while retaining conservative UNKNOWN for unclassified and lookalike exports.
- Evidence: `src/semantic/markdown_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` transformation, IR propagation, unclassified export negative, and project-local module negative. `tests/misc/testStdMarkdownEffectPropagation.vj` passed VM and separately built native O2; with all seven public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9875/9875`.
- Root cause: the public markdown wrapper import had no canonical trusted owner, so the deterministic renderer remained `UNKNOWN` at import boundaries. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.132. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.133 P3-04 trusted public std.re observation effect propagation - 2026-09-01
- [x] Propagate explicit effect metadata to canonical public `std.re` existing-handle matching and local text transformations while retaining conservative UNKNOWN for handle lifecycle and lookalike modules.
- Evidence: `src/semantic/re_function_effect_contracts.hpp` and the semantic import owner cover named and namespace imports. Midend tests passed the `PURE` observations, IR propagation, handle-creation negative, unclassified export negative, and project-local module negative. `tests/misc/testStdReEffectPropagation.vj` passed VM and separately built native O2; with all eight public effect-owner tests registered in the integration entry point, the current C++20 runtime suite passed `9915/9915`.
- Root cause: the public regex wrapper import had no canonical trusted owner, while handle lifecycle operations are backed by runtime-owned state. Metadata is assigned only from the canonical resolved stdlib path and export name; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.133. Remaining public stdlib owner contracts, listener-specific blocking admission, concurrent-access evidence, and the aggregate gate remain open.

### Stage12.134 P3-04 trusted public std.process blocking-effect propagation - 2026-09-01
- [x] Propagate explicit `BLOCKING | UNSAFE_NATIVE` metadata to canonical public `std.process.waitFor`, keep process observations conservative, and reject the public blocking member call from an async function before lowering.
- Evidence: `src/semantic/process_function_effect_contracts.hpp` owns the canonical `std/process.vj` export contract; `src/semantic/semantic_analyzer.cpp` canonicalizes the configured stdlib root, uses the true exported name for namespace and named imports, collects imported symbols before async-effect validation, and preserves the metadata through IR function references. `tests/integration/test_w15_midend_integration.cpp` passed the public process symbol, IR, unknown-export, and lookalike checks; the relevant public wrapper tests passed in the W15 run (158 assertions passed, with three unrelated pre-existing W15 fixture failures). `tests/misc/testStdProcessEffectPropagation.vj` passed VM and separately built native O2. `scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh` passed VM/native pure and public-observation positives plus direct-private and public-member blocking negatives. Current-source `zig build test-cpp20-runtime --cache-dir /tmp/vj-runtime-p304-process-final` passed `9862/9862`.
- Root cause: imported public effects were assigned after the pre-desugaring async check, and trusted owner lookup compared relative configured roots against canonical module paths while named aliases exposed local rather than exported names. The owning semantic import and phase-order paths now resolve these identities directly; no name-only inference, workaround, shim, fallback, or alias was added.
- Scope: closes only Stage12.134. Listener-specific blocking admission, concurrent-access evidence, remaining public owner contracts, and the aggregate gate remain open.

### Stage12.135 P3-04 request-local transport policy concurrent access - 2026-09-01
- [x] Remove the VJBlog module-global transport-policy cache and prove concurrent request isolation through real VM/native listeners.
- Evidence: `vjblog/src/api/transport.vj` now builds a request-local immutable `TransportPolicy`; `scripts/checks/product/vjblog/check_vjblog_request_scope_http.sh` rejects `cachedTransport*` globals and passed 16 overlapping `GET /api/posts` requests in both the VM listener and separately built native listener. Every response preserved the expected collection shape, its own `X-Request-ID`, and `Cache-Control: no-store, max-age=0, must-revalidate`. The current C++20 runtime wrapper suite passed `9905/9905`.
- Root cause: the generation-based four-cell module cache was a shared multi-field refresh boundary, not a request-owned atomic snapshot. The transport guard now reads environment values into one local policy per request; no lock workaround, compatibility shim, fallback, or alias was added.
- Scope: closes only Stage12.135. Listener-specific blocking admission, remaining public owner contracts, and the aggregate P3-04 gate remain open.
