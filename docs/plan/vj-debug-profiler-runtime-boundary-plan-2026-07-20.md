# VJ Debugger and Profiler Runtime Boundary Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Completed. DBP-001 through DBP-008 completed.
**Owner:** Portable VJ Language Platform.  
**Predecessor:** [VJ Release Binary Modularization Plan](vj-release-binary-modularization-plan-2026-07-20.md), `MOD-006`.

## 1. Purpose

This plan makes debugger and profiler implementation independently loadable
without violating VJ's single authoritative compiler/runtime core.

The completed `MOD-006` decision remains correct for the current code: the
debug server owns live parser, AST, semantic, IR, bytecode, VM, debugger, and
hot-reload objects directly. Splitting that code now would pass C++ ownership
across a shared-library boundary or create a second runtime. Neither is
allowed. This plan creates the missing boundaries first, then extracts real
on-demand backends.

## 2. Non-negotiable architecture contract

```text
bin/vj debug | bin/vj profile
             |
             v
libvj_core
  owns parser, semantics, IR, VM, GC, source/module identity, and object life
             |
             v
internal versioned C-compatible diagnostics ABI
             |
             +-- lib/vj/libvj_debug_backend
             +-- lib/vj/libvj_profiler_backend
```

- `libvj_core` remains the sole owner of all live compiler and runtime objects.
- Backend modules receive opaque session handles and fixed-layout request,
  response, event, and snapshot data only.
- No AST pointer, VM pointer, `std::string`, STL container, allocator-owned
  memory, exception, RTTI object, or ownership-bearing C++ object crosses the
  module ABI.
- Core owns allocation and release for ABI data. Every handle has explicit
  validity, cancellation, and teardown semantics.
- The diagnostics ABI is internal; the public C ABI under `include/vj/` is not
  silently changed or broken.
- Backends are package-relative, version-negotiated, hash-verified, and never
  searched through `PATH` or replaced with a static/system fallback.
- `vj run` and unrelated commands must not load either backend.
- No empty module, mock backend, compatibility shim, duplicated VM, or
  duplicate compiler pipeline is permitted.

## 3. Ordered task list

### DBP-001: Measure current diagnostic ownership and command contracts

**Status:** [x] Completed 2026-07-20. Evidence:
[`vj-debug-profiler-ownership-report-2026-07-20.md`](vj-debug-profiler-ownership-report-2026-07-20.md).

Map `vj debug`, `vj debug-server`, profiler public C ABI, and any trace/export
entrypoints from CLI through compiler/runtime ownership. Record command input,
output, state transitions, required source/bytecode metadata, live-object
dependencies, and package-size/loader baselines for each accepted target.

**Acceptance:** a checked-in ownership report identifies every live object that
currently prevents extraction and distinguishes required production commands
from unshipped or test-only facilities.

### DBP-002: Define the internal diagnostics ABI and lifecycle contract

**Status:** [x] Completed 2026-07-20. Contract:
[`diagnostics-runtime-abi.md`](../design/diagnostics-runtime-abi.md).
Focused verification: `zig build test-diagnostics-abi`; `zig build`; exported
core symbol `vj_diagnostics_core_get_api` verified by `nm`.

Create one versioned C-compatible internal ABI for diagnostic sessions,
execution control requests, immutable snapshots, event delivery, cancellation,
and deterministic teardown. Specify ABI version negotiation, ownership,
threading, re-entrancy, backpressure, failure, and unload rules.

**Acceptance:** compile-time ABI layout checks and focused lifecycle tests prove
that no C++ runtime object or allocator ownership crosses the boundary.

### DBP-003: Extract core-owned execution observation and control facade

**Status:** [x] Completed 2026-07-20. Lifecycle ownership evidence:
`VjDiagnosticsRuntimeSession` now owns VM, debugger, hot-reload teardown and
execution control for `vj debug`/`vj debug-server`; `VjDebugServer` uses a
core-private allocation sidecar so its public C struct layout is unchanged.
The legacy VM/debugger/hot-reload fields are borrowed observation mirrors only.
`launch` and `attach` create/adopt the session, and pause/continue/step/stop
and hot-reload lifecycle requests route through it. Verified with `zig build`,
real DAP `launch -> terminate` and `attach -> terminate` smoke sessions, and
`zig build test-repl` (27/27). Source, function, data breakpoint creation,
breakpoint clearing/ignore counts, and exception policy now also route through
the session and return only numeric IDs to the protocol layer; real DAP source,
function, and data breakpoint requests all returned verified IDs. Stack/frame,
variable, evaluation, and variable-write protocol paths now call the same
core-private facade rather than the debugger directly. The facade's raw
internal values never cross the diagnostics ABI; `DBP-004` will replace them
with immutable fixed-layout presentation records for backend use.

Opaque session cancellation is now bound to the core-owned runtime through a
private core hook: the public/internal diagnostics ABI still passes only the
opaque session and fixed-layout `CANCEL` request. `terminate` submits that
request rather than reaching the debugger directly. Focused ABI tests prove a
successful hook runs exactly once before the session becomes cancelled, while
a failed hook leaves the session active and closable; no VM pointer or runtime
allocator crosses the ABI.

Focused verification: `zig build`; `zig build test-diagnostics-abi`; `zig
build test-vm-debug`; `zig build test-repl` (27/27); real DAP source/function/
data breakpoint requests; real DAP pause/step/terminate requests; real DAP
launch and attach termination; and a failed-parse DAP launch followed by a
successful terminate. The only remaining direct debugger references in
`debug_server.cpp` are core-side construction, failure cleanup, and the VM's
internal event callback registration, not protocol command handling.

Refactor the VM/debugger integration so core exposes opaque diagnostic sessions
and fixed-layout control/snapshot operations. Preserve pause, resume, step,
breakpoint, stack/frame, variable, error, hot-reload, and cancellation behavior
without allowing backend code to construct or retain VM/compiler objects.

**Acceptance:** existing debug behavior passes through the facade, and tests
prove session invalidation and cancellation are safe during VM teardown and
failed compilation.

### DBP-004: Extract source, compiler, and bytecode diagnostic metadata

**Status:** [x] Completed 2026-07-20. `VJ_DIAGNOSTICS_ABI_VERSION` is now
version 2 and exposes only fixed-layout, immutable metadata requests and
snapshots for stack frames, locals, and globals. Core-private runtime capture
copies source/module identifiers, source paths, symbol names, bytecode offsets,
source lines, variable scope/slot flags, type names, and formatted values into
core-owned records. The DAP `stackTrace` and `variables` handlers now consume
and release those records through the session ABI; they do not receive
`VjStackTrace`, `VjVarInfo`, `VjValue`, `VjVM`, or debugger objects. A
launch-failure `stackTrace` ownership crash was also fixed by reading the JSON
array length before transferring that array to its response body.

Focused verification: `zig build`; `zig build test-diagnostics-abi
test-vm-debug`; and a real `vj debug` DAP session against
`tests/debug/diagnosticsMetadataFixture.vj` covering initialize, launch,
stackTrace, scopes, local/global variables, and terminate. The session returned
the fixture's source path and completed without a crash. ABI tests assert the
new records are standard-layout and prove metadata capture/release through a
core-private hook.

Move diagnostic metadata production behind core-owned immutable records with
stable source/module identity. A backend may query source locations, stack
frames, symbol names, and bytecode mapping, but must not invoke parser,
semantic analysis, IR construction, or bytecode generation directly.

**Acceptance:** debug presentation data is sufficient for current command
behavior while the backend has no parser, semantic, IR, or VM linkage.

### DBP-005: Establish the profiler event and sampling boundary

**Status:** [x] Completed 2026-07-20. ABI v3 provides a fixed-layout
`ProfileEventSink`; public time and memory profiler facades emit scope,
allocation, free, and GC facts with core-assigned opaque source IDs. No event
contains a VM value, VM pointer, allocation address, profiler object, or
ownership-bearing value. The source-side allocation map is core-private and is
active only while a sink is installed, so free events retain their byte count
without exposing addresses. The existing public report APIs retain their
source/binary-compatible core facade behavior while producing equivalent raw
facts for the versioned consumer; DBP-007 owns actual package-relative
aggregation/export extraction once a real profiler command or exporter exists.
Focused evidence: `zig build test-utils test-mem-profile
test-diagnostics-abi` passed with time profiler 19/19 and memory profiler
23/23, including sink registration, event ordering, stable source IDs,
allocation/free byte parity, GC facts, and zero callback delivery after sink
clear; `zig build` passed.

Keep minimal timestamps and event emission in core; move aggregation, sampling
analysis, report generation, and export formatting behind a versioned event
sink. Preserve the public profiler C ABI as a stable facade over the new core
contract rather than exposing backend internals.

**Acceptance:** disabled profiling has bounded, measured core overhead; enabled
profiling produces equivalent data through the event boundary; the public C ABI
remains source and binary compatible where promised.

### DBP-006: Extract the real debugger backend

**Status:** [x] Completed 2026-07-20. `lib/vj/libvj_debug_backend` now owns
DAP protocol handling and presentation while `libvj_core` retains the sole
diagnostics runtime session, compiler, VM, and hot-reload ownership. The core
loads the backend only from the package-relative `lib/vj/` path, verifies its
SHA-256 record in `MODULES.sha256` before `dlopen`, and validates exact backend
ABI version, struct size, and function table. `MODULES.sha256` is generated
for local installed bundles and formal release stages now declare the debug
module alongside existing optional modules. Focused evidence: `zig build`;
`zig build test-diagnostics-abi`; `zig build test-repl` (27/27); `zig build
test-hot-reload` (18/18); real `vj run` completed without loading the backend;
real DAP initialize/launch/hotReload/terminate loaded exactly once; and copied
bundle probes rejected missing, hash-corrupt, and ABI-mismatched debug modules
with actionable diagnostics. `otool -L` confirms the backend directly depends
only on `libvj_core` and system libraries, while source-boundary scanning found
no parser, semantic, IR, bytecode, VM, debugger, or STL runtime-object
references in backend protocol sources.

Move debug-server protocol handling, presentation, and command orchestration
to `lib/vj/libvj_debug_backend`. The stable CLI must load it only for debug
commands through the existing package-relative module loader and diagnostics
ABI.

**Acceptance:** normal execution never loads the backend; debug commands load
exactly one compatible backend; missing, corrupt, and ABI-mismatched modules
produce actionable errors; no backend code directly links parser/semantic/IR/VM
implementations.

### DBP-007: Extract the real profiler and exporter backend

**Status:** [x] Completed 2026-07-20. `vj profile <file.vj> [--format
text|csv|json|flamegraph]` now executes the existing `vj run` path and records
real total command duration in the core-owned profiler. Core copies aggregate
records into immutable fixed-layout snapshots; `lib/vj/libvj_profiler_backend`
sorts and renders the snapshot through a core-owned byte sink. The backend has
no `libvj_core` dependency and receives no profiler, VM, `FILE*`, or
allocator-owned object. It is package-relative, SHA-256 verified before load,
and exact-ABI checked. Release diagnostics now exercise its missing, symbol,
ABI, and hash-corruption paths. Focused evidence: `zig build`; `vj profile`
text/CSV/JSON/flamegraph command smoke tests; normal `vj run` trace with no
profiler load; one explicit `vj profile` trace with one load; copied-bundle
missing/hash-corrupt/ABI-mismatch rejection probes; `zig build test-utils`
(including profiler 19/19); `zig build test-mem-profile` (23/23); `zig build
test-diagnostics-abi`; `shasum -a 256 -c MODULES.sha256`; and `otool -L`
showing only system-library dependencies.

Ship `lib/vj/libvj_profiler_backend` only after a real profiler command or
exporter exists. It owns aggregation and output formats; core owns event
production and public C ABI forwarding.

**Acceptance:** normal execution never loads the backend; explicit profiling
loads it once; reports and exported data pass functional, ABI-negative, and
clean-host package tests.

### DBP-008: Release acceptance and regression gates

**Status:** [x] Completed 2026-07-20. Evidence:
[`vj-debug-profiler-dbp008-evidence-2026-07-20.md`](vj-debug-profiler-dbp008-evidence-2026-07-20.md)
and its target-indexed bloat/startup JSON reports. Formal macOS aarch64 and
native Linux aarch64 stages passed module-manifest, dependency-closure,
optional-backend negative, archive/SBOM, and clean-PATH gates; Linux aarch64
also passed an extracted clean-host Docker smoke. Linux x86_64 passed the same
structural Docker Compose and clean-host gates under QEMU, explicitly not as a
native performance result. The regenerated loader evidence proves normal
`run`, workflow, and native `build` load neither diagnostic backend, while
explicit `debug` and `profile` load exactly their matching hash-verified
backend. A real debug-server interposition defect was fixed by giving backend
implementation symbols a distinct private `vj_debug_backend_*` namespace.

Extend release staging with diagnostics-module manifest hashes, dependency
closure, ABI-negative checks, loader tracing, SBOM/checksum/signing coverage,
and clean-host command smoke tests. Regenerate package-size and cold/steady
startup comparisons against the `MOD-007` baseline.

**Acceptance:** target-native evidence proves that the two real backends are
optional, dependency-closed, correctly diagnosed when unavailable, and do not
regress normal `vj run` behavior or package integrity.

## 4. Completion rule

This plan is complete only after `DBP-001` through `DBP-008` have independent
implementation, focused verification, recorded evidence, and commits. A
documented non-extraction is permitted only when current evidence proves a
requested command cannot cross the contract safely; it must state the missing
boundary and leave the earliest required task unchecked.

## 5. Relationship to product roadmap

This is a portable-platform hardening plan. It does not authorize starting VJ
grammar-contract, Workflow Platform, Canvas, or distributed-control-plane work
out of the declared product order. It may begin only when the strategic roadmap
selects this follow-on hardening work.
