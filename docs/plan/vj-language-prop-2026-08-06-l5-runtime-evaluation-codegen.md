# VJ Language Change Proposal — L5 Runtime Evaluation and Code Generation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Proposal id:** `VJLANG-PROP-2026-08-06-l5-runtime-evaluation-codegen`  
**Owner:** VJ language foundation  
**Status:** L5-A implementation and local acceptance evidence complete; production acceptance remains externally gated  
**Linked foundation gate:** `VJLANG-FOUNDATION-016` /
`docs/plan/vj-language-foundation-change-gate-2026-07-29.md`  
**Process:** `VJLANG-LT-042` /
`docs/plan/vj-language-change-proposal-process-2026-07-30.md`  
**Parent contract:** `docs/plan/vj-language-introspection-contract-2026-08-05.md`

## 1. Scope and decision boundary

The current introspection contract deliberately ends at L4. L5 would add the
ability to turn metadata or source-like input into executable behavior at
runtime. This proposal opens the question without accepting the capability.

L5 is split into two independently gated features:

| Track | Capability | Default decision in this draft |
| --- | --- | --- |
| L5-A | Evaluate a bounded, typed expression or pre-approved program fragment | Not accepted |
| L5-B | Generate, compile, link, and load new VJ code at runtime | Not accepted |

Neither track may be implemented by extending `std.reflect` with an `eval`
function, interpreting arbitrary strings, or silently reusing compiler internals
without a capability and resource contract. The provisional public L5 ABI is
versioned, and its policy includes both peak allocation bytes and allocation
count budgets.

## 2. Product problem and reproducing fixtures (`042.1`)

This proposal requires a concrete product owner before acceptance. Plausible
product lanes are:

- **Compiler-tool:** a live rule engine that accepts user-authored, typed
  transformation expressions without restarting the host process.
- **Server/plugin:** tenant-scoped policy expressions that can be updated and
  rolled back without shipping a new binary.
- **Game/desktop:** user-authored formulas or mod scripts loaded into a
  deliberately sandboxed session.

These are candidate problems, not approval. The owner must select one lane,
define the trust boundary, and provide a before/after reproduction.

Required fixtures, to be created only after an owner is assigned:

- `tests/misc/testL5RuntimeEvalProduct.vj`
- `tests/misc/testL5RuntimeEvalRejected.vj`
- `tests/misc/testL5RuntimeCodegenProduct.vj`
- `tests/misc/testL5RuntimeCodegenRejected.vj`

The positive fixtures must prove a real product failure that the existing typed
API, `std.reflect`, derive generator, macros, or external process boundary
cannot solve. The negative fixtures must prove rejection of filesystem access,
native pointers, process spawning, unrestricted loops, unbounded allocation,
reflection authority escalation, and source/code injection.

## 3. Library/API alternative analysis (`042.2`)

Alternatives to evaluate before adding L5:

1. Build-time derive and macros for trusted, versioned generation.
2. A subprocess compiler or worker process with an explicit IPC protocol.
3. A declarative rule/schema engine with no general VJ execution.
4. A signed plugin/package artifact loaded through the existing release and FFI
   boundaries.
5. A WASM or equivalent separately sandboxed execution target.

L5 is justified only when these alternatives fail to meet a documented product
requirement. “Other languages support `eval`” is not a product justification.
For multi-tenant or untrusted input, the default recommendation is a separate
process or sandboxed artifact, not in-process L5.

## 4. Proposed semantics

### 4.1 Explicit capability object

Execution requires an unforgeable host-issued capability. An integer, string,
metadata ID, module name, or reflected function ID must never be sufficient.
The capability contains a policy version and explicitly scoped rights:

```text
L5Policy {
    evaluationMode: pure | isolated | hostGranted
    allowedTypes
    allowedFunctions
    allowedModules
    maxInstructions
    maxWallTime
    maxAllocations
    maxMemoryBytes
    maxOutputBytes
    allowAsync: false by default
    allowIO: false by default
    allowProcess: false and non-grantable to L5-A
}
```

Capabilities are non-serializable, non-reflectable, and bound to an execution
realm. Revocation must stop future work and reclaim the realm without leaving
partially committed mutations.

### 4.2 L5-A bounded evaluation

L5-A may evaluate only a typed, validated intermediate representation. Source
text is parsed and type-checked before execution; the runtime never evaluates
raw source strings. The initial pure mode permits literals, arithmetic,
conditionals, immutable aggregate construction, and explicitly allowlisted pure
functions. It excludes IO, mutation, reflection authority, native calls,
processes, dynamic imports, unrestricted recursion, and ambient globals.

Evaluation returns a typed result or a structured `EvalError` containing a
stable code, phase, and resource outcome. It must not throw implementation
exceptions across the public ABI or expose compiler memory.

### 4.3 L5-B runtime code generation

L5-B is a separate, later capability. Generated code must be compiled into an
isolated artifact with its own schema version, artifact identity, dependency
allowlist, resource budget, and revocation handle. Loading a generated artifact
must not mutate the host module graph or replace an existing function in place.

Hot replacement, if ever accepted, requires generation-based indirection,
active-call draining, rollback, and a proof that existing values and closures
retain valid ownership. Native code generation is prohibited in the first L5-B
phase; a portable bytecode or separate-process target must come first.

## 5. Security and isolation requirements

Acceptance requires an independent security review covering:

- parser/type-checker differentials and malformed IR;
- capability forgery, confused deputy, and cross-realm leakage;
- denial of service through instruction, recursion, memory, output, and compile
  budgets;
- side channels through timing, errors, metadata, and resource exhaustion;
- filesystem, network, environment, process, FFI, native pointer, and thread
  escape;
- GC lifetime, closure capture, cancellation, revocation, and rollback;
- artifact signing, dependency closure, cache poisoning, and stale schema IDs;
- VM/native semantic parity and clean-host behavior.

The security default is deny-all. A failed check must fail before execution or
publication. No compatibility shim may weaken a failed capability check.

## 6. Cross-cutting impact analysis (`042.3`)

| Surface | Required analysis before acceptance |
| --- | --- |
| Syntax / grammar | Decide whether L5 uses existing expression syntax, a new quoted IR format, or only host APIs; update RD/LL(*) and grammar budgets if syntax changes |
| Types / semantics | Define typed boundary, purity/effect system, lifetime, generics, closures, errors, and dynamic values |
| Runtime | Realm ownership, quotas, cancellation, revocation, GC, transaction/rollback, and deterministic failure |
| VM / native | Separate parity matrix for bytecode, native-disabled, and any later native target; no accidental host ABI escape |
| Diagnostics | Stable phase/resource/capability errors without leaking source, paths, secrets, or host internals |
| Formatter | Only required if syntax is accepted; no formatting that changes evaluation semantics |
| Editor / LSP | Never execute L5 during completion, hover, diagnostics, or indexing; generated artifacts need explicit provenance |
| Profiler / debugger | Separate realm and artifact identity; debugger access cannot become an execution capability |
| Documentation | Threat model, trust tiers, budgets, revocation, deployment guidance, and explicit non-goals |
| Release | Artifact signing, dependency closure, cache policy, clean-host verification, downgrade/revocation behavior |
| Migration | No implicit behavior change for existing `std.reflect`; L5 must be opt-in and versioned |

## 7. Required tests (`042.4`)

Before acceptance, the owner must provide:

- positive pure-expression and product-shaped tests;
- negative parser, type, capability, budget, cancellation, and revocation tests;
- cross-module and dependency-allowlist tests;
- VM/native parity tests, including explicit native-disabled behavior if L5-A
  begins as bytecode-only;
- malformed IR, stale artifact, signature, cache, and rollback tests;
- fuzz/property tests for the parser, validator, and resource accounting;
- clean-host and repeated-run determinism tests;
- independent sandbox escape and denial-of-service tests.

## 8. Implementation phases

1. **Proposal validation:** select one product lane, reproduce the problem, and
   complete the library/API alternative analysis.
2. **L5-A design:** specify typed IR, effects, capability ABI, realm lifecycle,
   quotas, cancellation, and structured errors. No code generation yet.
3. **Pure evaluator prototype:** bytecode-only, pure allowlist, deterministic
   budgets, no IO, no host mutation, with differential tests against typed VJ.
4. **Isolation review:** fuzzing, adversarial review, VM/native decision, and
   clean-host evidence. This phase may reject the proposal.
5. **L5-B design review:** only after L5-A is accepted; define artifact format,
   signing, dependency closure, load/rollback, revocation, and cache rules.
6. **Staged implementation:** separate-process or portable bytecode first;
   native runtime code generation remains a later proposal.

## 9. Foundation gate checklist (`042.5`)

- [ ] One concrete product lane and before/after fixture
- [ ] Library/API alternatives rejected with evidence
- [ ] Syntax/type/runtime complexity and effect model documented
- [ ] VM/native and supported-target impact documented
- [ ] Diagnostics, formatter, editor, debugger, profiler, docs, and naming impact documented
- [ ] Compatibility, migration, rejected alternatives, and non-goals documented
- [ ] Positive, negative, cross-module, parity, fuzz, security, and product tests defined
- [ ] Owning contract, focused checker, independent security review, and change record

## 10. Current implementation evidence

The first executable slice is now present behind the public C ABI in
`include/vj/l5.hpp` and `src/runtime/l5.cpp`. It uses the real LL(*) parser,
semantic analyzer, IR builder, optimizer, bytecode emitter, and isolated VM.
It provides a host-issued capability, pure/isolated policy boundary, source,
instruction, memory, and wall-time quotas, output-size enforcement,
revocation, deterministic artifact identity, versioned SHA-256 artifact
integrity, bounded mutation validation, explicit result/VM lifetime release,
and a generation store with active-generation selection and rollback. The
public bundle API accepts only host-supplied in-memory dependencies, validates
the complete bounded graph, links module-qualified exports, and rejects
missing or duplicate dependencies without filesystem fallback. It also
supports Ed25519 signatures over the canonical artifact digest and rejects
unsigned, tampered, untrusted, or revoked artifacts when signature-required
policy is enabled. Host-owned trust stores support explicit key registration,
revocation, rotation, atomic persistence, reload, and fail-closed schema
validation, POSIX owner-only `0600` persistence, and Windows protected
owner/SYSTEM ACL validation. Trust stores are still host-managed; L5 does not create or expose
trust roots to evaluated code.

The executable scenario matrix is recorded in
`docs/plan/vj-language-l5-scenario-matrix-2026-08-06.md` and currently passes
98/98 structural rows with explicit executable ownership markers (96 standard
rows plus 2 optional Windows rows) and
`zig build test-l5` passing 19/19 tests. The same
focused suite passes under `zig build -Dasan=true -Dubsan=true test-l5`; the
POSIX malicious-worker fixture also rejects a returned typed struct with the
right identity but a forged field schema. This is result-boundary evidence,
not Windows runtime evidence. The Windows LLVM CI job is now wired to execute
the same focused suite with the target-correct `.exe` worker path and then run
the matrix and introspection security checkers, but that hosted run has not
yet been observed from the current macOS environment. The standard hosted
acceptance job is `l5-posix-standard`, which runs the focused and ASan/UBSan
L5 suites on Ubuntu and macOS before the scenario matrix, introspection
contract, budget, clean-host release, LSP manifest, and security checkers.
The deterministic L5 fuzz target also completes 10000 mutated inputs without
a process crash or bytecode-lowering rejection; this is bounded corpus
evidence, not a claim that full sanitizer/libFuzzer coverage is complete.
The dedicated `test-fuzz-l5-libfuzzer` target now runs the public L5 ABI under
libFuzzer with ASan+UBSan using the deployed core library, structured L5 seed
inputs, and an explicit RSS ceiling.
The standalone `zig build test-l5-lsan` target runs 200 compile/execute cycles
across scalar, module, array, and malformed-source cases without a VJ-owned
leak report; it is separate from libFuzzer because libFuzzer's own RSS monitor
thread allocates outside the VJ ownership graph.
The reproducible Linux/aarch64 TSAN gate
(`scripts/tests/test_vj_l5_tsan_linux.sh`) completes 10000 deterministic fuzz inputs
with exit code 0 using a fresh container-local cache and the L5 minimal runtime.
The default full macOS ARM build still crashes during dynamic-loader startup
before the test suite begins. The captured crash is inside LLVM 18's
`libclang_rt.tsan_osx_dynamic.dylib`, in `sanitizer_procmaps_mac.cpp` while
walking the macOS 26.5.2 dyld shared cache; no L5 code reaches `main`. That is
an unresolved default LLVM/macOS toolchain gate, not a reported L5 race. The
focused macOS gate now supplies the LLVM 22 runtime explicitly and completes
the same 10000-input corpus.

The L5-focused build and the documentation/grammar contract checks pass. The
VM/native parity script passes all 19 fixtures; the L5 parity matrix also
executes the same artifact in VM and native targets for scalar and aggregate
results. The native pipeline passes
269/269 end-to-end tests, including typed dynamic `any` catches, union/nullable
catches, imported/generic catches, rethrow, and finally scenarios. The final
repair made typed catches test the preserved payload through `IR_TYPE_IS`,
resolved legacy identities at runtime in both VM and native paths, and
normalized the native `int64_t` type-test result to an IR boolean. This repairs
the language backend contract. An explicitly opted-in isolated pure native lane
now covers scalar expressions and bounded scalar/string/array/object pure module entries
through the deployed LLVM backend and the separate worker process, preserving
the VJ NaN-boxed value ABI. The worker transport now uses a bounded,
length-delimited wire format for scalar values and strings in both directions;
string ownership is re-adopted into a host VM result owner before the public
result is returned. Artifact signatures now retain and validate the bounded
`int`/`float`/`bool`/`string`/`any` parameter types before worker spawn; mismatched
and null typed arguments fail closed. Native compilation checks capability
revocation before and after compilation and charges compiler elapsed time against
the same native wall-time budget used by the worker. Native execution now
carries the policy allocation-count budget into the worker; input decoding and
result serialization are excluded from the user-execution meter, while value
allocations performed by the entry are counted and fail closed. Bounded user
struct values now carry a validated legacy type identity through the same wire
format, and recursive typed-array elements are validated before worker spawn;
opaque maps, closures, interfaces, and general native module ABI types beyond
bounded value forms above, runtime-dependent expressions, and
VM-equivalent cancellation remain open. The native worker now has a dedicated
Windows CreateProcess/Job Object dispatch path and Windows file-mapped cancel
byte handling. The worker-only build path now cross-compiles the isolated
worker for `x86_64-windows-gnu` without requiring the full host native-link
bundle; M91 verifies the resulting PE32+ artifact. Windows runtime execution,
including the CreateProcess/Job Object path, is retained as optional
portability evidence and is not required for the standard POSIX L5 gate.
Native execution now has an exact
translated-IR tick budget inside the isolated worker; it is not a
machine-instruction counter, and the worker maps budget exhaustion to an
instruction-limit result. For native execution, `max_instructions` is enforced
by a per-translated-IR instruction tick in the isolated worker. The result
reports the exact number of ticks completed for a successful native call;
budget exhaustion terminates the worker before a result can be published.
The native admission check now symbolically resolves bounded `LOAD_GLOBAL →
CALL` edges, rejects recursive call graphs, and fails closed for unresolved,
native, interface, or closure dispatch; acyclic direct helpers remain allowed.
The public VM target also accepts a bounded host scalar-argument vector for
product rules, rejects null/oversized vectors and forged heap values before VM
creation, and is exercised by the server/plugin product fixtures in
`tests/misc/testL5Runtime*.vj`. Output, random, process, filesystem, and
internal native bindings are rejected before compilation in both expression
and module-fragment paths.
Capability compile/execute operations now hold lifecycle leases; destruction
revokes first and waits for active operations to drain before freeing the
capability. The deterministic 10000-input fuzz target also passes under
ASan+UBSan; this remains bounded corpus evidence rather than full
libFuzzer/independent security approval.
The same wall-time budget is now enforced at parse, semantic, IR, optimizer,
and bundled-module compilation boundaries, with a matrix fixture for
compile-phase denial of service.
AST macro traversal now has an explicit bounded depth guard; an oversized
left-associated expression fails closed with a compile diagnostic instead of
recursing into arena corruption. This is covered by L5-M72. The worker wire lane
also covers bounded flat and nested array values in L5-M73/L5-M74, a bounded
nested dynamic object round-trip in L5-M75, native allocation-limit enforcement
in L5-M76, array object-graph roundtrip in L5-M77, and closure wire rejection
in L5-M78, explicit native-worker cancellation in L5-M79, forged heap pointer
rejection in L5-M80, malformed scalar result-wire rejection in L5-M81,
malformed usage-counter rejection in L5-M82, same-artifact VM/native scalar
and aggregate parity in L5-M83/L5-M84, string/object/nested aggregate parity in
L5-M86/L5-M87/L5-M88, typed-struct parity and mismatch rejection in
L5-M89/L5-M90, typed-struct malformed result rejection in L5-M96, and
cooperative worker cancellation protocol evidence in L5-M85. Object and
closure graphs are not unrestricted: object field count, recursive array depth,
element count, and wire-size limits are enforced at the wire boundary, while
unbounded closure capture and unsupported runtime graphs remain rejected.
The host validates both directions of the native wire boundary: heap-backed
inputs must be registered objects, scalar results must be valid non-pointer VJ
values, and worker-reported instruction usage must not exceed the capability
budget. M81, M82, and M96 exercise malicious worker fixtures for these checks;
the cross-platform C++ malformed-worker fixture now runs on Windows as well as
POSIX hosts, and the cooperative-cancellation protocol has a matching
dependency-free C++ worker on Windows. The
pure native lane configures LLVM with only the worker-local budget,
cancellation, and bounded value-wire conversion ABI; it does not share host-process
runtime pointers or capabilities. It accepts only the bounded pure module adapter and executes the
temporary image only through the separately installed `vj_l5_native_worker`
process. The
host rejects native execution when that worker is unavailable. Linux applies a
worker address-space limit; macOS uses parent-side worker RSS monitoring because
the supported host cannot lower its RSS rlimit. A low-memory worker termination
scenario is covered by the matrix. Cancellation is two-phase: revocation during
compilation is covered by L5-M79; after a worker starts, the host sets the shared
cancel byte, waits through a bounded grace period for cooperative exit, and only
then escalates if the worker does not stop. L5-M85 verifies the started-worker
protocol; it does not establish VM-equivalent cancellation on every platform.

The Windows target portability probe compiles and links the complete focused
L5 target. It uses `-Dl5_sanitizer_minimal=true` to produce a static focused L5
core without unrelated CAF or graphical runtime dependencies. The probe passed
the target-matched crypto headers, Windows-safe logging and RSS boundaries,
socket platform guards, complete libuv Windows source set, native dependency
archives, and Windows API import libraries. The macOS host cannot execute the
resulting `.exe`; hosted Windows runtime evidence remains optional.

The CI definition gives this optional evidence its own `l5-windows-runtime` job,
separate from the broader LLVM build-and-test job. It repeats the target-matched
vendor and LLVM setup, runs the focused Windows L5 suite, and runs the matrix and
introspection-security checkers in the same job. This improves evidence
availability when unrelated full-repository Windows tests fail, but it is still
only a gate definition until a hosted Windows run succeeds on this change set.

The complete `zig build test` gate was also rerun: 336/336 build steps passed.
The previously missing build-target owners for `test_build` and `test_cpp20_vm`
are now linked and pass. The previously observed LL(*) parity failure for
`import_macro_module_comptime_contract` was fixed at the parser boundary by
preserving top-level empty statements with explicit statement classification;
`zig build test_llstar_vs_recursive` now reports 74/74 passing checks. The
constant-fold test fixture was corrected to keep folded values live through
a real return use; optimizer semantics were unchanged. The L5-focused target
and the 269-test native pipeline remain green.

A full macOS TSAN build was also attempted with the explicitly pinned LLVM 22
runtime. It reached the test phase but remains a non-L5 toolchain/repository
gate at 322/336: the existing `vj`, `test_vm`, `test_diagnostics_abi`, and HTTP
regression dependency chain failed under that sanitizer configuration. The
dedicated L5 TSAN corpus remains green; it is not evidence for a
full-repository TSAN pass.

This evidence closes the local standard POSIX L5-A implementation gate, but
does not close production acceptance: general native L5 execution and
independent security review are still open. Windows runtime evidence is
optional and does not block the standard gate. The dependency bundle is
bytecode/VM-only and requires the
host to provide the complete in-memory graph; arbitrary filesystem module
loading remains forbidden. Cooperative cancellation and realm-local peak/count allocation
quotas and active-artifact lease draining have executable tests. Concurrent
generation selection and rollback now have a lease-backed scenario, but this
does not yet prove complete cross-realm GC ownership or independent security
acceptance.

The concurrent scenario exposed process-wide VM object/GC bookkeeping. L5 now
guards VM execution and returned-value destruction with a runtime gate. This
closes the observed corruption path, but it is safe serialization rather than
parallel realm-local GC isolation.

Published artifact destruction also waits for any execution result owner to be
released, so a returned VM value cannot outlive the bytecode module it references.

## 11. Decision

**Decision:** L5-A implementation and local evidence are complete; production
acceptance remains deferred pending independent security review, full-build
TSAN/toolchain
evidence, and the remaining gates above. The C ABI is opt-in and provisional; no syntax or
`std.reflect` behavior is changed.

**Current hard rule:** Standard POSIX L5 remains unavailable in production VJ
artifacts until this proposal changes from `deferred` to `accepted` and every
standard gate above has executable evidence. Optional Windows evidence does not
change that standard decision.
