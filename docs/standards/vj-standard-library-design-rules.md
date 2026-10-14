# VJ Standard Library Design Rules

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Normative
**Version:** 1.8
**Date:** 2026-09-23
**Scope:** `stdlib/std`, `stdlib/express`, native standard-library owners, VM
bindings, native bindings, startup images, and public documentation/examples.

This document is the hard-rule source for the VJ standard library. It records
the design philosophy adopted after comparison with Rust, Go, Java, C++, Zig,
Python, and Node.js. The goal is not to copy one language. The goal is to
combine explicit contracts, predictable ownership, composable capabilities,
asynchronous I/O, and low startup cost into one coherent VJ model.

The cross-language evidence and migration queue live in
`docs/plan/vj-standard-library-cross-language-audit-2026-09-23.md`; historical
research is in `docs/research/vj-standard-library-design-philosophy-audit-2026-09-22.md`.
Those documents do not override this normative standard. The API inventory
script is heuristic triage only and cannot certify conformance.

Research sufficiency and implementation conformance are separate decisions.
The current comparison is sufficient to govern the design direction; it does
not establish whole-library conformance. Further progress MUST prioritize
owner-level API migration and behavioral evidence over repeating broad
language surveys. Audit status MUST distinguish `design-aligned`,
`surface-audited`, `owner-verified`, `cross-lane-verified`, and
`performance-verified` as defined in Rule 20.

## 1. One operation has one primary failure contract

Every public operation MUST have exactly one canonical failure/absence
contract. For VJ APIs, recoverable outcomes MUST use one of these shapes:

- `Result<T, E>` when failure carries actionable error data;
- `Option<T>` when absence is normal and is not an error;
- a direct value only when failure is impossible under the documented contract;
- a thrown or fatal error only for violated invariants, programmer misuse, or
  process-level failure.

VJ deliberately standardizes on `Result` and `Option` for recoverable outcomes;
this is a VJ language decision, not a claim that Rust, Go, Java, Python, and
Node.js all use the same mechanism. Those languages differ in syntax and
runtime policy, but their APIs document how callers observe absence, failure,
and exceptional conditions. A VJ operation MUST NOT expose parallel sentinel,
boolean-plus-global-error, throwing, and `Result` spellings as equal canonical
alternatives. Legacy forms may remain only while an explicit migration task
owns their removal.

## 2. Failure MUST NOT be encoded in ordinary values

`-1`, empty strings, `false`, `null`, and out-of-band global error state MUST
NOT represent failure when `Result` or `Option` can express the contract. A
valid zero, empty payload, false value, or empty collection MUST remain
distinguishable from failure.

## 3. Resource ownership MUST be explicit at the VJ boundary

Native handles MAY remain in the C ABI, but new VJ APIs MUST expose a stable
resource type or domain wrapper instead of raw integer-handle reasoning. Every
resource type MUST specify:

- creator and owner;
- close behavior and idempotence;
- invalid-after-close behavior;
- transfer and borrowing rules;
- cancellation behavior;
- cleanup on VM shutdown and native failure.

A transparent alias such as `type Connection = int`, an `object` record carrying
an integer, or an `any` value with a documentation comment does not satisfy this
rule. The type system and every execution lane MUST prevent an ordinary integer
or a resource from another domain from being passed as the resource. If VJ
cannot currently express that distinction, the owning language/type-system and
compiler ABI work is a prerequisite; the standard library MUST NOT claim the
typed contract is complete or add a second wrapper spelling around the same
integer API.

Garbage collection does not replace lifecycle semantics for sockets, files,
database results, tasks, buffers, or other external resources.

## 4. Sync and async APIs MUST preserve semantic identity

An asynchronous operation MUST preserve the value and error meaning of its
synchronous counterpart while adding explicit scheduling, cancellation, and
continuation behavior. Blocking filesystem, database, and network work MUST
NOT execute on the listener or owner event loop.

## 5. The core MUST stay small and capability-oriented

Foundational packages MUST expose small composable capabilities such as
reader, writer, closer, stream, handler, and cancellation contracts. Framework
packages MAY compose those capabilities, but ordinary standard-library I/O MUST
NOT require Express-shaped request or response objects.

Frameworks, drivers, templates, logging backends, and vendor integrations MUST
remain above portable language/runtime contracts.

## 6. Abstractions MUST preserve cost transparency

A convenience API MAY allocate or materialize, but every hot-loop capability
MUST provide a lower-level borrowing, streaming, iterator, buffer, or frame
path. JSON objects and `any` values are boundary tools; they MUST NOT be the
default representation for internal data movement or canonical async results.

The normal handler path MUST avoid public `Request`/`Response` materialization
when a frame-oriented path can preserve the same semantics.

## 7. Cancellation and shutdown are part of every long-running contract

Every task, stream, timer, worker operation, and other long-running async API
MUST define pending, completed, failed, cancelled, and shutdown states.

Cancellation MUST be observable by the owner, MUST NOT silently close
unrelated resources, and MUST NOT leave detached work without a terminal
publication path.

## 8. Standard-library layers MUST be demand-driven

The portable core, runtime primitives, standard library, drivers, and
frameworks MUST have explicit dependency layers. A minimal program MUST NOT
pay for unused framework/provider registration or aggregate module admission.

Imports MUST be side-effect safe. Startup images and reusable artifacts MUST
admit only the required dependency closure. Broad capability coverage MUST NOT
enlarge the startup cost of a program that does not use it.

## 9. The compilation pipeline is resumable, not a mandatory startup ritual

The conceptual pipeline is:

`source -> parse -> semantic analysis -> IR -> bytecode/native artifact -> VM initialization`

This pipeline MUST be resumable at the latest valid artifact boundary. A valid
module cache, linked artifact, or startup image MUST NOT repeat earlier stages.
Dependency fingerprints MUST invalidate only the changed module and its actual
dependents; unrelated semantic or code-generation work MUST remain reusable.

The runtime MUST distinguish source-cold, prepared/warm, and native startup in
both tracing and benchmark reports.

An execution that performs source parsing, semantic analysis, or source-entry
code generation MUST NOT be reported simply as a `startup-image` execution.
Artifact labels MUST state whether the entry itself was restored or compiled;
restoring a dependency image while compiling the entry is a mixed execution
mode and MUST be labeled as such. Startup traces MUST report these phases
independently so an image/cache label cannot conceal frontend work.

## 10. VM, optimized, native, and startup-image lanes MUST be semantically equal

The interpreter, baseline compiler, optimizing tier/JIT, native backend, and
startup-image restore path MUST agree on values, errors, ownership, lifecycle,
cancellation, empty/zero/null behavior, and observable ordering.

Every public operation requires positive and negative tests for the VM and
native lanes. A performance claim MUST identify the lane, artifact state,
startup state, and whether it measures startup or steady state.

## 11. Dynamic typing MUST be explicit and contained

Gradual typing and reflection are supported VJ capabilities, but `any` MUST be
confined to documented dynamic boundaries such as reflection, foreign data,
or explicitly dynamic user APIs. It MUST NOT become the canonical type of
Promise results, task completion, database rows, network frames, or resource
ownership when a stable type can express the contract.

## 12. Naming and API shape MUST be singular and composable

New VJ-facing APIs MUST use the repository's camelCase naming convention and
one canonical spelling. A second spelling such as `len`/`size` or
`free`/`close` requires a documented semantic distinction and migration owner.

Public APIs SHOULD compose through typed values, iterators, `Option`, `Result`,
and small interfaces rather than JSON-shaped protocol objects. JSON remains
appropriate at serialization and external-protocol boundaries.

## 13. Contract closure is required before an API is considered complete

A standard-library change is incomplete until it has:

1. an owning implementation path;
2. a documented value, error, ownership, and lifecycle contract;
3. focused positive and negative tests;
4. VM/native parity evidence;
5. startup and hot-path cost evidence where applicable;
6. an explicit migration or compatibility-removal status for replaced APIs.

Inventory counts, registered symbols, passing happy-path tests, or a single
benchmark MUST NOT be treated as contract closure.

## 14. Evidence and change governance

Each change MUST identify which rule it satisfies and which owner enforces it.
Rule violations MUST be fixed in the owning language/runtime/stdlib layer;
call-site aliases, fallback branches, helper-call compatibility paths, and
benchmark-only workarounds are not accepted as closure.

The standard-library philosophy audit is supporting research. If a future
proposal changes one of these rules, it MUST update this document first and
record the rationale, affected APIs, migration plan, and new acceptance gates.

## 15. Existing API cleanup MUST converge, not accumulate

When an audit finds an existing public API that violates these rules, the
owner MUST plan convergence on one canonical contract and remove the violating
implementation. Adding a better-named checked/typed variant beside the legacy
one is an intermediate migration state, not a completed design or an
acceptable final result.

Before deleting or replacing a public API, the owner MUST inventory all VJ,
VM, baseline/tiered, native ABI, startup-image, test, example, and documentation
call sites. The migration MUST update those consumers and then delete the old
public signature, native registration, compiler lowering, and obsolete tests
that assert the bad behavior. If source compatibility must be broken, the
change must say so explicitly and update versioning/release notes; it MUST NOT
silently preserve the old behavior through aliases, overloads, sentinels, or
compatibility wrappers.

A module is not conformant while the canonical operation remains split
between an old ambiguous implementation and a newer checked implementation.
The accepted end state is one default contract per operation, with explicit
low-level variants only where their semantics are genuinely distinct (for
example, a documented blocking operation versus a non-blocking one).

## 16. Cross-lane value identity MUST be fixed at its owner

If a value has a dedicated runtime representation but the public VJ signature
erases it to `any`, or a VM value is lowered to a different native ABI shape,
the owner MUST repair the type/representation boundary. It MUST NOT add a
source-only annotation or wrapper that leaves VM, optimizing tiers, native
code, and serialized artifacts with different contracts.

The owner must trace the value from the VJ declaration through semantic type,
IR, VM value, native call ABI, GC/resource ownership, serialization, and
diagnostics. A typed standard-library surface is complete only when this path
preserves the same semantic value and lifecycle in each supported execution
lane.

## 17. Error payloads MUST retain actionable type and context

Wrapping an arbitrary `object` or `any` in `Result<T, E>` does not by itself
make the failure contract typed. Recoverable errors MUST expose a documented
stable error kind and the context needed to act on the failure (for example,
operation, resource/path, and underlying cause where applicable). Callers
MUST be able to distinguish expected cases such as not-found, invalid input,
closed resource, cancellation, timeout, and I/O failure without parsing an
unstable message string. Error conversion across VM/native/async boundaries
MUST preserve that identity and context.

## 18. Native value lookup MUST have bounded cost and explicit reclamation

A native value MUST NOT be represented by an unbounded process-global table
whose per-operation lookup scans all previously created values. Hot-path value
access MUST NOT serialize unrelated instances behind a process-global lock
when ownership can be local to the value or execution owner. The representation
MUST provide bounded-complexity lookup and an explicit reclamation path tied to
the VJ value's lifetime, VM shutdown, or a documented external-resource close
contract.

Backing storage and views MUST have distinct, documented copy/aliasing
semantics. A shared view MUST retain its backing owner; mutable sharing MUST
define its concurrency behavior. Native and VM lanes MUST release the backing
allocation exactly once and preserve the same visible mutation and lifetime
semantics. Replacing a linear scan with a faster table is not closure if the
process-lifetime leak or missing owner remains.

## 19. Capability abstractions MUST be justified by use and cost

Small interfaces, iterators, views, streams, and structured task scopes are
useful when they enable independent implementations, composition, bounded
transfer, or ownership safety. They MUST NOT be added merely to imitate another
language's API shape. Each abstraction MUST document its execution model,
buffering/backpressure behavior, allocation and ownership cost, and terminal
states where relevant. Concrete low-level and ergonomic high-level operations
may coexist when they have genuinely distinct contracts; duplicate spellings
with the same semantics may not.

## 20. Conformance MUST be reported as evidence, not inferred from intent

The existence of a normative rule, type, helper, module, or native symbol MUST
NOT be presented as proof that the standard library conforms. Every
conformance statement MUST name its scope and evidence level:

- `design-aligned`: the documented target principles are coherent and
  supported by primary sources;
- `surface-audited`: public declarations and representative call sites have
  been inspected and gaps recorded;
- `owner-verified`: implementation, lifecycle, and failure behavior have
  focused positive/negative evidence at the owning layer;
- `cross-lane-verified`: VM, baseline/optimized, native, and artifact paths
  preserve the same contract where those lanes are supported;
- `performance-verified`: startup and hot-path costs have reproducible,
  workload-specific measurements.

An API or module MUST NOT be called conformant based only on a heuristic
inventory, export count, documentation, or happy-path test. Whole-library
conformance MUST NOT be claimed until every public operation has an explicit
owner and status, all blockers have migration/removal tasks, supported-lane
parity gates pass, and the audit records the exact tested revision and
commands. Unknown or untested behavior remains `not verified`, not implicitly
conformant.

The audit MUST maintain a module-level scorecard with these independent
dimensions: public contract coherence, error/absence semantics, resource and
async ownership, composability/ergonomics, platform availability, API
stability, execution-lane parity, and measured cost. Each dimension MUST be
reported as `conformant`, `partial`, `nonconformant`, or `not verified`, with
source/test evidence and an owner. A single aggregate percentage MUST NOT be
reported: the dimensions are not interchangeable, and heuristic signature
counts do not establish their truth. An audit covering representative modules
MUST state explicitly that it is not a whole-library verdict.

The standard library MUST be evaluated against each reference language's
documented engineering property, not by superficial syntax similarity. An
audit MUST distinguish (a) shared properties such as understandable failure,
visible lifetime, composability, and predictable evolution, (b) deliberate VJ
choices such as canonical `Result`/`Option`, and (c) properties not yet
verified in VJ. Borrowing a principle MUST NOT be reported as implementation
conformance until the owning API and behavior satisfy the relevant rule.

The audit MUST distinguish a deliberate VJ policy from a property shared by
the reference languages. In particular, VJ's canonical `Result`/`Option`
choice, gradual typing, and cost-aware borrowing model are VJ design decisions
informed by comparative research; they MUST NOT be described as mechanisms
universally used by Rust, Go, Java, Python, Node.js, C++, or Zig. Alignment is
about explicit and composable contracts, not surface imitation.

VJ's resumable compilation, artifact reuse, and source-cold/prepared/native
startup acceptance requirements are VJ product/runtime performance policies.
They MUST NOT be presented as universal standard-library design principles
derived from the comparison languages.

The authoritative evidence record and migration queue are
`docs/plan/vj-standard-library-cross-language-audit-2026-09-23.md`. It MUST
record primary external sources, repository paths and observed signatures,
inventory limitations, and next owner tasks. Historical research may retain
the broader record but MUST NOT override this standard or the current audit.

## 21. API ergonomics MUST be judged against real usage

Standard-library design MUST account for the complete user path: discover the
module, import only what is needed, perform the common operation with a small
number of clear calls, handle failure, and release or cancel owned work. An
API is not considered well-designed merely because its low-level contract is
sound; common usage MUST remain direct and documented, with explicit advanced
forms where they materially add control.

Before introducing a broad capability family or changing a foundational
contract, the owner MUST include representative beginner, application, and
performance-sensitive call sites. These examples MUST use the canonical API,
compile/run in the supported lanes, and demonstrate expected cleanup and error
handling. If using the API requires undocumented native knowledge, sentinel
interpretation, unrelated module imports, or repeated manual conversion, that
is a design defect to fix at the owning layer rather than in examples.

## 22. Public API stability MUST be explicit and intentionally managed

Every public standard-library package and operation MUST declare its stability
state: experimental, stable, or deprecated. Stable APIs MUST change
compatibly by default. A breaking correction MUST identify the affected
versions, migration path, removal point, and release-note entry before the
change is accepted; silently changing semantics or retaining two permanent
canonical spellings is forbidden.

Deprecation MUST name the replacement and explain any semantic differences.
Where a breaking change is necessary, provide a migration window and a
mechanical migration path when practical. Security fixes and corrections to
documented undefined behavior may require an exception, but the exception and
impact MUST be recorded. Experimental APIs MUST be visibly marked so users do
not mistake them for a stability commitment.

This rule adopts the mainstream engineering property of predictable API
evolution, not a promise that VJ must copy Go's particular compatibility
guarantee. The VJ release policy determines the exact duration and versioning
mechanism; until that policy exists, a public API MUST NOT be described as
stable without an explicit compatibility owner and commitment.

## 23. Error identity and operational context MUST survive API boundaries

Recoverable error values MUST carry a stable machine-readable kind/code and
actionable operation context. Human-readable messages MAY change and MUST NOT
be the only supported discriminator. Wrapping, async resumption, native
conversion, serialization, and logging MUST preserve the stable identity and
underlying cause where applicable. Public documentation MUST state which
properties are stable and which are presentation text.

## 24. Platform availability MUST be part of the public contract

Every platform-dependent or provider-backed API MUST document its supported
platforms, required backend/provider, and behavior when that capability is
unavailable. An API MUST NOT imply universal availability merely because its
symbol is present in the standard-library namespace. Capability detection and
failure MUST use the module's canonical typed contract and stable error kind;
platform-specific semantic differences MUST be documented and tested on each
supported target. Portable-core APIs MUST have Linux and macOS evidence, which
are VJ's declared standard acceptance platforms.

This rule adopts the property that availability and platform variation are
discoverable; it does not require VJ to duplicate another language's package
layout. The current audit directly observes platform variation documented by
`std.time.parse`; other per-export availability remains an owner-audit task.

## Adopted cross-language principles

| Source language | Principle adopted by VJ |
|---|---|
| Rust | Explicit ownership and typed recoverable failure |
| Go | Small interfaces, simple composition, errors with context |
| Java | Predictable resource scopes and mature lifecycle contracts |
| C++ | Cost transparency, deterministic native cleanup, views |
| Zig | Explicit control, small runtime assumptions, compile-time clarity |
| Python | Broad capability coverage behind import/layer boundaries |
| Node.js | Event-loop scheduling, streaming, and asynchronous I/O |
| Go, Python, Java, Node.js | Predictable public API evolution and stable machine-readable errors |
| Python, Java, Node.js | Explicit platform/module capability availability |

These are design inputs, not permission to duplicate each ecosystem's entire
surface. VJ's language-specific contribution is gradual typing and ergonomic
values at explicit boundaries without making dynamic representation the default
inside the runtime.

## Comparative audit scope and limits

The cross-language comparison MUST be based on official language/runtime
documentation and inspected VJ declarations and implementations. It MUST
separate:

1. properties actually shared across the reference languages (understandable
   failure, ownership/lifecycle, bounded async behavior, composability, and
   documented cost);
2. ecosystem-specific mechanisms (Rust `Result`, Go value-plus-error, Java
   exceptions/`AutoCloseable`, Node Promise/stream APIs, Python exceptions and
   importable modules, Zig error unions/allocator parameters); and
3. deliberate VJ policy choices (one canonical `Result`/`Option` recoverable
   API, gradual typing, and a cost-transparent low-level path).

No comparison may claim that all mainstream languages share VJ's exact syntax
or failure mechanism. Alignment means that a VJ caller can predict success,
absence, failure, ownership, cancellation, blocking, buffering, and cost; it
does not mean surface-level API imitation.

The audit MUST state its repository scope, inspected modules and call sites,
official source set, date/revision, heuristic-tool limitations, and unverified
areas. Export counts and automated scans are triage evidence only. They MUST
NOT be converted into quality scores or whole-library conformance claims.
Conformance status MUST use the evidence levels in Rule 20 and name the exact
scope; the whole standard library remains `not verified` until every public
operation has an owner and migration status plus the required lane evidence.

The current evidence record is
`docs/plan/vj-standard-library-cross-language-audit-2026-09-23.md`. Its
primary-source review includes the official [Rust standard library and
`Result`](https://doc.rust-lang.org/std/), [Rust ownership](https://doc.rust-lang.org/book/ch04-00-understanding-ownership.html),
[Effective Go](https://go.dev/doc/effective_go), [Go cancellation](https://go.dev/doc/database/cancel-operations),
[Go compatibility guidance](https://go.dev/doc/go1compat), Node.js v26
[filesystem](https://nodejs.org/api/fs.html), [streams](https://nodejs.org/api/stream.html),
[event-loop guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop),
and [error-code contract](https://nodejs.org/api/errors.html), the [Python 3.14
standard-library reference](https://docs.python.org/3/library/index.html) and
[asyncio cancellation](https://docs.python.org/3/library/asyncio-task.html),
Java SE 26 [`java.base`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/module-summary.html),
[`AutoCloseable`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/lang/AutoCloseable.html),
and [`Deprecated`](https://docs.oracle.com/en/java/javase/26/docs/api/java.base/java/lang/Deprecated.html),
the [Zig 0.15.1 language reference](https://ziglang.org/documentation/0.15.1/),
and Swift's [standard library](https://www.swift.org/documentation/standard-library/)
and [Core Libraries](https://www.swift.org/documentation/core-libraries/).
These sources support design constraints only; they do not prove VJ
implementation conformance.

The 2026-09-23 refresh also checked the current Rust standard-library
organization and explicit owned/borrowed collection forms, Go's small I/O
interfaces and contextual errors, Java's deterministic `AutoCloseable`
cleanup, Node.js v26 event-loop/worker-pool and stream backpressure contracts,
Python's broad but modular standard library, and Zig's explicit error and
allocator effects. These primary sources reinforce that there is no single
mainstream syntax to copy. They support the contract properties above, not a
claim that VJ already implements them. The current audit's direct examples
from `std.db`, `std.fs`, `std.task`, `std.bytes`, `std.net`, and `std.result`
show unresolved public-contract conflicts; whole-library conformance remains
`not verified`.
