# Package-Local Execution Design

## Decision

VJ will publish each checked package as an immutable execution unit. A product
closure will contain a primary package and authenticated dependency units; it
will not concatenate their type graphs and function tables before execution.

The current `CheckedProgramTablesLinker` path is therefore a migration bridge,
not the target execution architecture. It copies every package graph, rebases
all table words, relocates every instruction, and then runs a second full
admission over the copied catalogue. The source admission trace measured this
as the dominant avoidable startup cost:

- package dependency admission: 7.996 ms;
- checked-program lowering: 8.668 ms;
- linked-table initial admission: 5.502 ms;
- linked-table publication: 5.698 ms.

The replacement must preserve the package-local admission result and perform
only closure authentication and symbol relocation at product startup.

The first migration step now admits the app package independently, reuses the
installed dependency's authenticated function/type certificates, and relocates
the certificates while constructing the temporary linked catalogue. This is a
transitional reduction of repeated dependency admission; the ordinary runtime
still uses the linked catalogue until package-local frame ownership is wired
through `CheckedComponentProgram` and job frames.

The transition is now guarded by closure-level contract checks. Imported direct
calls must match parameter scalar types, canonical type identities, result type,
and asynchronous `Task` behavior. Imported function values must match their
canonical function signature. Malformed certificate sizes and unsupported
multi-package external-value ownership fail closed instead of being inferred.
These checks are part of publication correctness, not a benchmark shortcut.

## Runtime model

Each package unit owns:

- its authenticated package identity;
- its immutable checked type graph and aggregate layouts;
- its admitted function bodies and frame layouts;
- its globals, literals, captures, and host contracts;
- its tier state for baseline, native, JIT, trace, and AOT execution.

A closure owns only:

- the ordered package set and dependency edges;
- an identity-to-unit map for package and function identities;
- validated call relocations and function-value relocations;
- the primary entry identity;
- shared scheduler, GC, cancellation, host-effect, and shutdown contracts.

Function calls cross a package boundary through an authenticated
`CheckedFunctionId`. The runtime resolves that identity to a package-local
function slot and enters the target unit with its own frame/type owner. A
package-local slot is never interpreted as a slot in another package.

## Invariants

1. A package unit is admitted exactly once for a given immutable package
   identity.
2. Closure linking cannot mutate a package unit or rewrite its type graph.
3. Every relocation names an authenticated caller and target package/function
   identity and carries the checked signature and argument shape.
4. Cross-package calls validate the target unit owner and signature at closure
   publication; the hot path uses the resulting immutable relocation.
5. A function value carries its package identity and local symbol identity, not
   a process-global concatenated integer.
6. GC roots, host resources, async tasks, cancellation, and shutdown retain the
   package unit owner until all dependent activations finish.
7. Tier promotion is per package/function identity and shares the same
   relocation contract. Promotion never creates a second semantic program.
8. Artifact loading restores package units and closure relocations directly;
   it does not rebuild a linked catalogue.

During source admission, an imported `FunctionId` or `CallDirect` is a symbolic
external identity. Local type transfer keeps its canonical caller-side type
anchor and does not index the caller's function-signature table with the
external symbol. Closure publication then validates the target package,
signature, argument shape, and asynchronous flag.

The primary package is explicit metadata, not an inference from vector order.
The product compiler records the application package and its function count;
publication preserves that declaration, rejects a conflicting first package,
and rejects multi-package metadata without a primary owner. A component frame
may retain a temporary execution index, but its owner must resolve to the
authenticated primary package unit before it can be published.

Source publication now retains the independently admitted app and dependency
owners through the component boundary. Artifact format v13 persists the
authenticated owner tables, transfer facts, and function certificates for
each package, so a multi-package artifact can reconstruct the same
`PackageUnit` identities used by source execution. Older artifact versions
remain identity-only: they validate package identity and relocations but do
not claim reconstructed dependency units and must not be treated as equivalent
to v13.

## Mature mechanisms to adopt

- **V8/Node.js:** isolate-local immutable code metadata, handles for cross-space
  references, and explicit activation ownership for asynchronous work.
- **Go:** package export data and linker symbols remain package-qualified; the
  linker resolves symbols without re-type-checking every imported package.
- **Rust/LLVM:** crate/module metadata is checked at its owning boundary and
  later code generation consumes stable item identities and relocations.
- **JVM/.NET:** constant-pool and method-token resolution separates class/module
  linking from execution frames and preserves owner identity.
- **Swift:** resilient module boundaries keep layout and ownership decisions
  local while exposing validated ABI contracts.
- **LuaJIT:** hot traces refer to stable prototype/function identities and can
  deoptimize to the owning interpreter state.

These mechanisms are not copied mechanically. The common design principle is
that imported code is authenticated once at its owner boundary and referenced
through stable identities; it is not recompiled into the caller's semantic
graph on every startup.

Primary references:

- Go compiler export data: <https://go.dev/src/cmd/compile/README>
- Rust metadata loading: <https://doc.rust-lang.org/stable/nightly-rustc/rustc_metadata/index.html>
- JVM run-time constant pools and dynamic linking: <https://docs.oracle.com/en/java/javase/26/docs/specs/jvms/>
- Cargo package metadata: <https://doc.rust-lang.org/cargo/commands/cargo-metadata.html>

## Migration order

1. Add a package-unit owner that retains the existing admitted source/artifact
   program and its immutable layouts.
2. Add a closure resolver that validates package/function relocations without
   concatenating tables.
3. Teach `CheckedComponentProgram` and job frames to resolve a target through
   `(package identity, local function symbol)` and retain the target unit owner.
4. Move function values, direct calls, indirect calls, and asynchronous task
   completion to the same resolver.
5. Make the ordinary product compiler publish package units plus a closure.
6. Remove `CheckedProgramTablesLinker` from the ordinary product path only
   after Express-shaped HTTP and VJ Blog pass the complete correctness gate.
7. Delete the bridge and duplicate selectors after source-cold, artifact,
   tier, lifecycle, and equivalent Node.js measurements are re-established.

## Acceptance

The redesign is accepted only when:

- app and dependency units are each admitted once;
- closure publication performs no second full CFG/type admission;
- cross-package synchronous and asynchronous calls preserve values, errors,
  cancellation, GC roots, host effects, and shutdown;
- ordinary source and artifact paths use the same package-unit contract;
- the existing equivalent workload is rerun after correctness acceptance.

Until those checks pass, no new Node.js performance claim is published.
