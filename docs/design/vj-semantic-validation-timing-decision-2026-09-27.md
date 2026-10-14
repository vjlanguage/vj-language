# Semantic Validation Timing Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Selected by user; read-only checked-program publication is implemented for the currently checked language subset; complete language coverage and runtime integration remain incomplete
Scope: When source-level semantic errors must be reported relative to program execution

## Decision question

The confirmed legacy cold-start profile attributes less than 1 ms to parsing,
about 92–96 ms to source-interface preparation, and about 118–124 ms to
semantic analysis. These intervals overlap. Parsing is not the measured
dominant cost. The replacement therefore needs an explicit rule for which
source errors must be found before the program can perform observable work.

This decision does not select an implementation language, parser, type system,
intermediate representation, code format, runtime, or build system.

## Options

### A. Validate all reachable source before `main`

Resolve and check every source unit reachable from the entry point, including
all function bodies, before executing user code. A body that is never called
may still contain an error that prevents the program from starting. Code
generation and optimization may be deferred after semantic validation.

This matches the compile-before-run contract of statically checked toolchains
such as Go and Swift. Go documents `go run` as compiling and running the main
package, while Swift's compiler describes semantic analysis as producing a
fully type-checked AST that is safe for code generation. This does not imply
that VJ should use either compiler's implementation. See [Go `run`](https://go.dev/cmd/go/?m=old),
[Swift compiler architecture](https://www.swift.org/documentation/swift-compiler/).

### B. Validate only declarations at startup; check function bodies on demand

Resolve imports and public interfaces before `main`, then check a body only
when it is called. This can reduce startup work but allows errors in an
unreached body to remain undiscovered during a successful run. It changes the
observable boundary between compile-time and runtime errors.

V8's lazy parser is designed for JavaScript's dynamic execution model: it can
avoid fully parsing and compiling function bodies that do not execute. V8's
Sparkplug compiler also receives bytecode after the JavaScript frontend has
already performed variable resolution and desugaring. These are relevant
startup mechanisms, but they do not establish that lazy semantic validation
fits VJ. See [V8 lazy parsing](https://v8.dev/blog/preparser) and
[V8 Sparkplug](https://v8.dev/blog/sparkplug).

### C. Separate fast emission from semantic checking

A fast emitter can produce executable code while a separate checker performs
full static validation. Running the program before the checker finishes makes
the result depend on scheduling and can expose side effects before a later
compile error. Waiting for the checker before `main` has the same validation
barrier as Option A, while the extra pipeline adds coordination and failure
modes.

TypeScript documents a related split: esbuild can strip types quickly but does
not type-check; its documentation requires a separate `tsc` check when that
guarantee is needed. This is useful for editor/build workflows but does not
remove the validation cost from a command that promises checked execution. See
[esbuild's TypeScript behavior](https://esbuild.github.io/content-types/#typescript)
and [TypeScript compiler options](https://www.typescriptlang.org/docs/handbook/compiler-options).

## Selected policy

The selected policy is Option A: all semantic errors in the entry point's
reachable source graph must be reported before `main` or any user-visible side
effect. This includes errors in uncalled function bodies. The user selected
complete static checking on 2026-09-27. Runtime-dependent behavior remains a
runtime concern; this policy does not attempt to predict dynamic I/O results.
If the product instead chooses a dynamic language model, specify its runtime
error semantics separately rather than presenting lazy static checking as
equivalent to eager checking.

Within Option A, the compiler may defer machine-code generation, optimization,
or code loading for a function body, but it may not defer semantic checks that
determine whether the program is valid. No background checker may report a
startup-blocking error after user code has begun.

This is a semantic recommendation, not a performance claim. It preserves a
clear failure boundary and avoids execution-order-dependent type errors. It
also accepts full reachable-program analysis on cold source runs, so meeting
the startup target depends on reducing the real frontend cost, not hiding it.

This decision selects *when* validation completes, not the complete static
semantics. It does not by itself select inference rules, coercions, overload
resolution, definite assignment, mutability rules, generic constraints,
exhaustiveness, effects, or the representation of checked programs. Those
require a separate language contract grounded in actual VJ program behavior
and explicit design decisions. No checker may silently treat unsupported or
unknown syntax as valid to satisfy this timing policy.

## Required invariants if accepted

- Import resolution and all selected static checks for the reachable program
  finish before `main`.
- An invalid uncalled function in a reachable source unit fails before any
  application listener, database mutation, or other user-visible side effect.
- Diagnostics and acceptance results are deterministic across compiler worker
  counts.
- Deferred code generation cannot change diagnostics, type identities, or
  program behavior.
- Ordinary validated artifacts may reuse completed semantic work only when
  their source, language-semantics version, target, and compiler identity are
  validated. An artifact is not a substitute for the cold-source measurement.

## Acceptance tests and performance gate

Before implementation is considered correct, a shared semantic fixture suite
must show that errors in called and uncalled functions are reported before
execution, valid reachable programs run, unreachable unimported modules do not
affect a program, and diagnostic output is deterministic across worker counts.
Side-effect sentinels must remain untouched when semantic validation fails.

Benchmark the selected representative applications through ordinary
`vj run app.vj`, first from clean source and then from a valid artifact. Report
frontend phase costs without instrumentation in the scored runs. The cold
source path must meet the active paired 2x gates; if it does not, profile and
redesign the frontend or language contract. Do not weaken validation silently
or use a prepared-only path to claim a pass.

## Decision record

On 2026-09-27, the user selected complete static checking before execution,
including uncalled function bodies in reachable source units. This decision
sets language behavior; it does not claim that an implementation or performance
gate has passed.
