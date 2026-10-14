# VJ Replacement Runtime Principles

Status: active replacement design. This document records mechanisms to evaluate
for the greenfield runtime; it is not evidence that the mechanisms are already
implemented.

## Design decision

VJ must separate source admission, package publication, loading, and execution.
An ordinary `vj run app.vj` launch may compile a changed source graph, but it
must publish one authenticated relocatable package and make later launches load
that package without rebuilding the graph. Runtime execution must start from a
stable baseline representation and promote hot regions through measured,
proof-carrying tiers.

Published checked artifacts are immutable package images. On POSIX hosts, the
loader may map an artifact directly only after the package manifest has
authenticated its content digest. Untrusted direct paths retain a bounded copy
loader so concurrent truncation is reported as an ordinary load error rather
than becoming a process fault. The mapping remains read-only through decoding,
while decoded tables take ownership of their data. This follows zero-copy image
loading used by mature runtimes without weakening the artifact validation
boundary.

## Mechanisms to borrow

| VJ boundary | Mature mechanism | VJ adaptation | Acceptance evidence |
| --- | --- | --- | --- |
| Module and package identity | Go export data and Rust metadata artifacts | Persist canonical module interfaces, dependency identities, type layouts, and function records separately from executable code | A source edit invalidates only its dependent closure; unchanged packages are loaded without re-analysis |
| Incremental checking | Swift dependency tracking and LLVM ThinLTO summaries | Use content-addressed queries for parsing, name resolution, type checking, and lowering; retain complete static checking for the reachable graph | Cold and unchanged relaunch traces show cache hits by phase and preserve diagnostics for uncalled bodies |
| Baseline execution | V8 Ignition/Sparkplug and JVM class loading | Load compact checked code and relocations first; avoid rebuilding AST, CFG, or call tables during load | Loader performs authentication and relocation only; no source admission or graph flattening on a valid package |
| Hot execution | V8 feedback-directed tiering, LuaJIT traces, JVM profiling | Promote whole proven regions or functions using stable call-site feedback; deopt to the baseline owner on failed assumptions | Promotion reduces validated-response CPU on a real workload and preserves identical results under invalidation |
| Native representation | Rust/LLVM relocation and Swift SIL ownership boundaries | Keep values, ownership, safepoints, and effect capabilities explicit in the published contract; remove helper-mediated calls where a direct ABI is proven | Machine-call ratio and helper-call ratio are recorded; no benchmark-only entry path exists |
| Memory and ownership | Go GC write barriers, Rust ownership, JVM safepoints | Define one runtime owner for task, object, frame, and code lifetimes; make publication and cancellation explicit ownership transitions | Stress tests cover GC, cancellation, publication failure, and shutdown without leaks or stale handles |
| Asynchronous execution | V8 resumable promises and microtask scheduling | Represent suspension as a persistent continuation owned by the task store; scheduler dispatch is a runtime boundary, not a native-frame escape | Await/resume/cancel/error ordering and resource release are validated on the product path |

## Required implementation order

1. Freeze package identity, interface, relocation, invalidation, and ownership
   contracts. Keep full static validation before publication.
2. Replace source-cold repeated lowering with authenticated incremental package
   publication. The first launch may pay compilation cost; unchanged launches
   must not.
3. Make the baseline call ABI direct for eligible published code and record
   rejected calls by owning reason. Do not add isolated opcode or function
   special cases without a package-level contract.
4. Add feedback-driven promotion and deoptimization on the same published
   ownership graph. Promotion is valid only after baseline and optimized code
   share the same semantic certificate.
5. Integrate the persistent continuation scheduler for asynchronous code, then
   retire the old native-frame escape path after product gates pass.

## Non-negotiable checks

- Every published artifact is content-addressed, authenticated, relocatable,
  and invalidated by source, dependency, compiler, or runtime contract changes.
- A valid artifact load does not parse source, re-run semantic admission, or
  reconstruct a flattened dependency graph.
- Optimized tiers cannot weaken static checking, ownership, GC, cancellation, or
  shutdown semantics.
- Performance claims use the ordinary product path, equivalent workloads, and
  separate source-cold, artifact, and steady-state measurements.

## Mechanisms beyond asynchronous execution

Asynchronous continuations are only one runtime boundary. The replacement also
adopts the following mature-runtime principles for synchronous execution and
startup:

| Concern | Mature reference | VJ decision | Verification gate |
| --- | --- | --- | --- |
| Value representation | Rust enums and ownership, Swift value semantics | Keep a canonical typed-slot representation with explicit reference publication; do not convert every value through a generic boxed object at a call boundary | A checked operation has one owner and one representation across interpreter, native, JIT, and AOT tiers |
| Function entry | JVM resolved call sites and V8 feedback-directed entry points | Publish an immutable direct-site dispatch class (`Asynchronous`, `NativeSynchronous`, or `Managed`) with the authenticated target and parameter moves | Loading a package reconstructs dispatch descriptors without rediscovering the target class from source bodies |
| Native call shape | LLVM/Swift specialization and LuaJIT trace exits | Keep one proof-carrying synchronous entry ABI; nested calls stay in the same typed activation when their certificate permits it, and materialize a managed frame only at an explicit effect or ownership boundary | A real product workload records route counts and identical results for native and managed fallback paths |
| Package loading | Go export data, JVM class linking, V8 snapshots | Separate immutable package publication from executable loading; loading performs authentication, relocation, and binding only | Artifact startup trace contains no source parsing, semantic admission, or repeated dependency flattening |
| Memory ownership | Go GC barriers, Swift ARC, Rust lifetimes | Give task, frame, object, and code image one declared owner and explicit transfer rules; no tier may create an untracked root | Cancellation, collection, publication failure, and shutdown release every owner exactly once |
| Optimization feedback | JVM tiered compilation, V8 ICs, .NET PGO | Treat promotion facts as package/runtime metadata, invalidate them with the package contract, and deopt to the same baseline owner | Promoted output passes the same semantic contract and invalidation returns to baseline without rebuilding the source graph |
| Standard-library boundary | Go packages, Rust crates, Node built-ins | Keep host effects behind stable capability interfaces; implementation language is replaceable without changing VJ semantics | HTTP, filesystem, database, crypto, and process effects pass the same capability and error contract in every tier |

These decisions are architectural constraints for the replacement, not claims
that every mechanism is already complete. The next implementation cut is the
published direct-site dispatch class and its product-path route accounting;
performance is reported only after a workload exercises both the native and
managed routes.

## Cross-language implementation rules

The references above are engineering constraints, not a list of libraries to
copy. Each subsystem has one selected mechanism and one owner boundary:

| Subsystem | Selected mature idea | VJ implementation rule | Explicitly rejected shortcut |
| --- | --- | --- | --- |
| Package identity and reuse | Go export data, Rust metadata, Swift dependency tracking | Persist canonical interfaces, dependency fingerprints, layouts, and body identities; invalidate by the complete dependency and toolchain contract | Rebuilding every imported module on every launch |
| Synchronous calls | LLVM/Swift direct ABI plus JVM resolved call sites | Resolve a call once into an authenticated immutable dispatch record; pass typed slots directly when the record proves the layout, otherwise enter the managed activation boundary | Re-running generic call classification at every invocation |
| Values and aggregates | Rust enums, Swift value semantics, JVM tagged references | Keep one canonical value/layout contract across interpreter, native, JIT, and AOT; copies and reference publication are explicit operations | Boxing every argument into a generic object at the boundary |
| Memory and code lifetime | Rust ownership, Go write barriers, JVM safepoints | A package generation owns descriptors and code; frames/tasks own live references; collection, invalidation, and shutdown use explicit hand-off points | Raw pointers retained by a tier or a detached compiler job |
| Tiering | V8 feedback vectors, JVM tiered compilation, LuaJIT traces, .NET PGO | Promote only from measured feedback and a shared semantic certificate; invalidate optimized code back to the same baseline body | A separate optimized runtime with duplicated semantics |
| Async | V8 resumable promise continuations and microtask scheduling | Suspend into a persistent task-owned continuation and resume through the scheduler; no native stack is required to remain live | Escaping a native frame and reconstructing a child task ad hoc |
| Host and standard library | Go packages, Rust crates, Node built-ins | Expose stable capability and error contracts; implementations may be native, VJ, or foreign without changing language semantics | Letting platform-specific helpers become implicit language behavior |

The implementation order follows the dependency graph: package identity and
value/ownership contracts first, direct synchronous dispatch second, baseline
and tier promotion third, and persistent async continuation after those
contracts are shared. A change is accepted only when it preserves the same
checked package and runtime invariants at every tier.

This gives the non-async work the same discipline as the V8 async design: the
runtime boundary is persistent and explicit, while Rust/Go/Swift/LLVM/JVM
mechanisms supply the data and ownership rules underneath it.

## Current replacement decisions

The references are assigned to specific VJ boundaries. VJ does not copy one
runtime wholesale or use one language as the answer to every problem.

| VJ boundary | Primary references | Mechanism to adopt | Required VJ invariant |
| --- | --- | --- | --- |
| Package identity and incremental admission | Go export data, Rust crate metadata, JVM class files | Publish immutable package identity, dependency digests, declaration interfaces, and checked executable bodies as one versioned owner | An unchanged package is loaded without rebuilding its transitive declarations |
| Semantic call graph | Rust monomorphization inputs, Go export data, JVM linking metadata | Type checking publishes canonical callable edges and substitutions; lowering consumes those facts without rescanning every body | Every lowered call has one authenticated target, signature, receiver mapping, and generic instance |
| Value representation | Swift layout metadata, Rust enums, JVM field descriptors | Centralize layout and calling convention decisions in an immutable type/layout table | A value has one representation at each ABI boundary; tiers cannot reinterpret it differently |
| Ownership and resource release | Rust ownership/drop, Swift ARC, Go structured cleanup | Make package owners, executable bodies, tasks, and host handles explicit owners with deterministic release edges | No borrowed pointer crosses a package-generation or task lifetime; shutdown releases every owner once |
| Synchronous execution tiers | LuaJIT traces, JVM tiering, V8 baseline/Turbofan | One checked call graph feeds interpreter, baseline native, tiered JIT, trace, and optional AOT tiers | Tiers share checked semantics and invalidation epochs; promotion cannot change observable behavior |
| Scheduling and cancellation | Go work scheduling/context cancellation, Swift structured concurrency | Keep scheduler ownership separate from callable execution; cancellation and shutdown propagate through task trees | A task has one parent, one terminal state, and one release path |
| Async continuation | V8 Promise/`async` lowering and microtask checkpoints | Suspend into a heap-owned continuation/task record and resume through the scheduler | Await preserves locals, exception state, cancellation parent, and generation identity across suspension |

The immediate implementation order is:

1. publish semantic callable edges during admission;
2. make checked lowering consume those immutable edges;
3. persist the package owner and executable-body generation;
4. route all synchronous tiers through the same checked owner;
5. implement V8-style heap continuations for async calls;
6. validate lifecycle, invalidation, cancellation, and shutdown before Node
   comparison.

Optimizing native instructions before the package owner and call graph are
persistent only moves the repeated admission cost between tiers; it does not
remove the root cause.
