# Source-Cold Lazy Executable Lowering

Status: replacement design contract. This document is not an implementation or
performance result.

## Problem

The source startup trace shows that semantic package work and executable
lowering are coupled. VJ must statically validate all transitive function bodies
before user-visible effects, but it currently also lowers every admitted
execution instance before the first request. That makes source startup pay the
cost of executable CFG construction even for bodies that are never entered by
the initial workload.

The target is the mature-language split used by V8-style lazy compilation and
by package systems that persist checked metadata: semantic validity is a
package property; executable code is a demand-driven tier owned by the runtime.

## Boundary confirmed in the current source

The repository already contains a deferred semantic-body mechanism in the
legacy VM path (`SemanticAnalyzer::defer_function_bodies` and
`semantic_materialize_function_body`). It cannot be enabled for the current
C++ product by flipping that flag: the replacement contract requires complete
static validation of every transitive body before user-visible effects, while
`CheckedCompilationGraph::admit` deliberately rejects declaration-only source
owners. Reusing that flag unchanged would weaken the language contract and
reintroduce the retired VM's source semantics.

The replacement must retain the complete checked source owner and defer only
executable CFG/native lowering. `CheckedSourceOwner` is the appropriate
lifetime boundary because it pins the analyzer, arena, AST annotations, type
context, and checked graph together. A deferred runtime descriptor may borrow
none of those objects directly; it must hold the owner plus an authenticated
function identity and body digest. This is the required bridge between the
existing semantic checker and the new C++ runtime, not a compatibility switch.

## Contract

1. The front end parses and semantically validates the complete transitive
   static-import graph, including uncalled bodies, before `main` or any
   user-visible effect.
2. Validation publishes immutable function identities, signatures, capture
   layouts, type facts, and source fingerprints. No unchecked AST or inferred
   type may cross into the runtime.
3. The source owner initially contains executable lowering only for the entry
   closure required to establish the first product result. Other validated
   bodies retain an authenticated lowering descriptor: package identity,
   function identity, source span, checked body digest, and required type/layout
   owner generations.
4. A first call to a deferred body submits a lowering job to the package owner.
   The caller remains in the managed scheduler state until the job publishes a
   complete immutable function body. Concurrent callers share the same job;
   they never lower the body independently.
5. Publication is atomic. A failed lowering job leaves the descriptor retryable
   or permanently rejected with a stable diagnostic; it never installs a
   partial CFG or code pointer.
6. Tier promotion consumes the published function body. It cannot trigger
   semantic analysis, rediscover imports, or rebuild package ownership.

## Ownership and lifecycle

The checked package owner owns deferred descriptors and their source/check
fingerprints. A lowering job owns temporary AST/CFG storage until publication.
The linked closure owns symbol relocations and package-to-owner bindings. The
runtime owns active frames and code tiers. Package invalidation cancels queued
lowering jobs for that generation and retires published code after active
frames quiesce.

## Required boundaries

- **Semantic boundary:** complete static validation and type identity creation.
- **Lowering boundary:** one function body, one owner generation, one atomic
  publication.
- **Call boundary:** a deferred call is a scheduler operation, not a direct
  jump into source or an unvalidated fallback.
- **Tier boundary:** interpreter/baseline/JIT/trace code all consume the same
  published body and value/layout contract.
- **Failure boundary:** diagnostics and cancellation are attached to the
  lowering job; no caller may observe an incompletely published body.

## Migration order

1. Add deferred descriptors to `CheckedSourceProgram` and serialize their
   authenticated fingerprints in the package owner format.
2. Add a single-owner lowering job registry keyed by `(package generation,
   function identity)` with shared completion state.
3. Make the managed call path resolve descriptors before native admission.
4. Lower only the initial entry closure on source startup and verify that all
   other bodies remain semantically checked but executable-lazy.
5. Retire eager body lowering after correctness and source-cold startup traces
   prove that deferred bodies are not hidden behind a benchmark-only path.

## Acceptance

The implementation must preserve complete static validation, exact diagnostics,
direct-call and closure semantics, cancellation, GC roots, and package
invalidation. A source-cold trace must show deferred bodies are not lowered
before first readiness, while a representative workload must still validate
all responses and exercise the same business logic as Node.js. Only then may
startup and runtime performance be compared.

## Generation lifetime implementation slice

The current product now transfers an opaque shared generation token from the
frontend storage owner to `CheckedSourceProgram`. The token pins the analyzer,
arena, source text, parser, package session, and type context through component
execution, while remaining absent from serialized artifacts. Future lowering
providers must attach to this token through a typed owner interface; they must
not cast the opaque token in generic runtime code or retain raw analyzer
pointers.

## Typed provider contract for the next implementation

The lowering provider is a compiler-owned interface, not a cast of the opaque
generation token. Its minimum request identity is:

```text
BodyRequest {
    package_generation: PackageGenerationId
    function: CheckedFunctionId
    body_fingerprint: BodyFingerprint
}
```

The provider returns either a complete immutable `CheckedFunctionTables` body
or a stable diagnostic. It must verify that the request generation is still
current before publishing. The package owner stores one shared in-flight job
per `BodyRequest`; callers observe the same result instead of starting
duplicate lowering work.

The provider contract has four invariants:

1. The request contains no raw AST, `Type*`, parser, arena, or analyzer pointer.
2. A successful result has already passed the same CFG and type admission used
   by eager lowering; a partial table is never observable.
3. Publication is compare-and-publish against the requested package
   generation. An invalidated generation can only produce a cancellation or
   stale-generation error.
4. The owner token is retained by the provider implementation, while the
   generic runtime sees only the request, immutable result, and diagnostic.

This separates the V8-style demand decision from the Rust/Go/Swift-style
ownership and invalidation rules. It also gives the five execution tiers one
body source: interpreter, native baseline, JIT, trace, and AOT all consume the
same published checked tables.

## Implementation slice currently accepted

The first implementation slice is the authenticated provider registry already
used by the C++ component owner. It owns one provider per function identity,
shares concurrent requests through one future, and invalidates providers,
jobs, and published bodies together when the package generation changes. The
runtime request carries no compiler callback.

The provider currently returns an already-published immutable body. This is an
ownership and invalidation milestone, not deferred lowering and not a startup
result. The next slice must introduce a source-owned lowering context with
these properties:

1. `CheckedExecutionInstances` and its type-substitution graphs are owned by
   the checked source generation, not a stack frame in `lower_impl`.
2. Function, lambda, host, global, and type identity maps are immutable after
   semantic admission and are shared by body jobs.
3. Each job lowers into private literal, capture, and capture-type pools.
4. Publication relocates private pool indices into generation-owned ranges and
   validates every instruction before exposing the body.
5. The source owner retains the typed generation token until all jobs and
   active frames are gone.

No runtime or tier code should be changed until this context exists. That order
prevents a deferred job from borrowing an analyzer, arena, or mutable global
pool and makes the eventual source-cold change independently testable.

## Current call-boundary finding

The current C++ execution owner still indexes `source()->functions()[index]`
from native frame entry and from managed frame binding. Replacing that access
with a registry lookup before persisting a body owner would either copy every
`CheckedFunctionTables` value or create a second table owner, both of which
would preserve the startup cost and violate the single-body-source rule.

Therefore the next integration cut must first make an immutable body provider a
property of `CheckedComponentProgram`. The provider must return a borrowed
view backed by the package owner for already-published bodies, and a shared
publication future for deferred bodies. Only after that owner exists can the
native and managed call sites stop indexing the eager table vector. This is a
structural prerequisite, not a reason to add a lookup cache around the current
vector.

## Call-site publication boundary

Source publication now separates caller metadata from callee execution metadata.
Building a source direct call-site records the checked signature, argument
slots, receiver, package identities, and relocation target. It does not build
the callee frame, operation table, native instruction storage, or call target
object. The scheduler and native activation boundary demand the callee plan
immediately before its first activation through the per-function single-flight
gate. Image hydration retains eager target restoration because its serialized
image contract promises a complete authenticated execution catalog.


## Current implementation evidence

The source publication path now preserves the lowering owner through publication, publishes lazy ordinary function declarations, and materializes a function body only when its plan or authenticated image requires it. Deferred bodies update their complete value/local type roots before frame planning, and call-site indices are admitted after the body is published. Artifact image encoding reads the executable body owner rather than the source placeholder. A real source program with a direct `main` to `helper` call completed through `vj run` in Debug and ReleaseFast builds. This does not yet establish linked dependency correctness or performance parity.
